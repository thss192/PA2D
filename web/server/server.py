#!/usr/bin/env python3
"""PA2D playground compile service.

POST /compile  {"code": "...", "example": "demo"}
  -> {"js": "/new/api/build/<hash>.js", "wasm": "...", "cached": bool, "ms": int}

Compiles user C++ against the prebuilt libpa2d.a with Emscripten.
Serialised (one compile at a time) because the box has 2 vCPU / 1.8 GB.
"""
import hashlib
import json
import os
import re
import subprocess
import threading
import time
import socketserver
from http.server import BaseHTTPRequestHandler, HTTPServer


class ThreadingHTTPServer(socketserver.ThreadingMixIn, HTTPServer):
    daemon_threads = True

API_ROOT = "/home/prismarch/new/api"
CACHE_DIR = os.path.join(API_ROOT, "build")
WORK_DIR = "/opt/pa2d-web2"
BUILD_SCRIPT = os.path.join(WORK_DIR, "build_user.sh")
CHECK_SCRIPT = os.path.join(WORK_DIR, "check_user.sh")
MAX_CODE = 64 * 1024
COMPILE_TIMEOUT = 150
CHECK_TIMEOUT = 45
RATE_LIMIT = 8          # requests per window per IP
CHECK_PER_MIN = 20
RATE_WINDOW = 60.0

os.makedirs(CACHE_DIR, exist_ok=True)

_compile_lock = threading.Lock()
_rate = {}
_rate_lock = threading.Lock()
_pending = 0
_pending_lock = threading.Lock()
_check_lock = threading.Lock()
_check_pending = 0
_check_cache = {}
_check_rate = {}
_check_rate_lock = threading.Lock()
_check_cache_lock = threading.Lock()

# The compiler runs unprivileged: nobody can only read the PA2D tree and the
# shared Emscripten cache, so a malicious #include cannot reach secrets.
SETPRIV = ["/usr/bin/setpriv", "--reuid=65534", "--regid=65534", "--clear-groups"]
BUILD_ENV = dict(os.environ, HOME="/tmp", EM_CONFIG="/opt/emsdk/.emscripten")

def allow(ip):
    now = time.time()
    with _rate_lock:
        hits = [t for t in _rate.get(ip, []) if now - t < RATE_WINDOW]
        if len(hits) >= RATE_LIMIT:
            _rate[ip] = hits
            return False
        hits.append(now)
        _rate[ip] = hits
        return True


def allow_check(ip):
    now = time.time()
    with _check_rate_lock:
        hits = [t for t in _check_rate.get(ip, []) if now - t < 60]
        if len(hits) >= CHECK_PER_MIN:
            _check_rate[ip] = hits
            return False
        hits.append(now)
        _check_rate[ip] = hits
        return True


def sanitize(code):
    # Reject obvious filesystem/exfiltration attempts; the compiler itself runs
    # as nobody, but reject the obvious escapes anyway.
    # Reject obvious filesystem/exfiltration attempts; the compiler itself runs
    # The compiler itself runs as nobody, but reject the obvious escapes anyway.
    if re.search(r'#\s*include\s*[<"]\s*/', code):
        return "absolute include paths are not allowed"
    if re.search(r'#\s*include\s+[A-Za-z_]', code):
        return "include 只能写字面量路径"
    if "../../" in code or "..\\.." in code:
        return "parent-directory paths are not allowed"
    return None


class Handler(BaseHTTPRequestHandler):
    server_version = "pa2d-compile/1.0"

    def _send(self, code, payload, ctype="application/json"):
        body = payload if isinstance(payload, bytes) else json.dumps(payload).encode()
        self.send_response(code)
        self.send_header("content-type", ctype)
        self.send_header("content-length", str(len(body)))
        self.send_header("cache-control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, fmt, *args):
        print("%s - %s" % (self.address_string(), fmt % args), flush=True)

    def do_GET(self):
        if self.path == "/health":
            self._send(200, {"ok": True, "compile": True})
            return
        if self.path.startswith("/build/"):
            name = os.path.basename(self.path)
            if not re.fullmatch(r"[0-9a-f]{16,64}\.(js|wasm)", name):
                self._send(404, {"error": "not found"})
                return
            path = os.path.join(CACHE_DIR, name)
            if not os.path.exists(path):
                self._send(404, {"error": "not found"})
                return
            with open(path, "rb") as f:
                data = f.read()
            ctype = "application/wasm" if name.endswith(".wasm") else "text/javascript"
            self._send(200, data, ctype)
            return
        self._send(404, {"error": "not found"})

    def handle_check(self):
        """Fast syntax-only check so the UI can show errors before compiling."""
        ip = self.headers.get("x-real-ip") or self.client_address[0]
        if not allow_check(ip):
            self._send(429, {"error": "检查请求太频繁，请稍后再试"})
            return
        try:
            length = int(self.headers.get("content-length", "0"))
            payload = json.loads(self.rfile.read(length).decode("utf-8-sig"))
            code = payload.get("code", "")
        except Exception:
            self._send(400, {"error": "JSON 解析失败"})
            return
        if not isinstance(code, str) or not code.strip() or len(code) > MAX_CODE:
            self._send(400, {"error": "代码为空或超过 64KB"})
            return
        bad = sanitize(code)
        if bad:
            self._send(200, {"ok": False, "cached": False, "ms": 0,
                             "errors": [{"line": 0, "col": 0, "msg": bad, "severity": "error"}],
                             "log": bad})
            return
        if "int main" not in code and "main(" not in code:
            self._send(200, {"ok": False, "cached": False, "ms": 0,
                             "errors": [{"line": 0, "col": 0, "msg": "缺少 main()", "severity": "error"}],
                             "log": ""})
            return

        digest = hashlib.sha256(("v2|" + code).encode("utf-8")).hexdigest()[:24]
        now = time.time()
        with _check_cache_lock:
            hit = _check_cache.get(digest)
            if hit and now - hit[0] < 600:
                self._send(200, hit[1])
                return

        global _check_pending
        with _check_lock:
            if _check_pending >= 2:
                self._send(429, {"error": "检查排队中，请稍后再试"})
                return
            _check_pending += 1
        src = "/tmp/pa2d-check-%s.cpp" % digest
        started = time.time()
        try:
            with open(src, "w", encoding="utf-8") as f:
                f.write(code)
            try:
                os.chmod(src, 0o644)  # 编译器以 nobody 运行
            except OSError:
                pass
            try:
                proc = subprocess.run(
                    SETPRIV + ["/bin/bash", CHECK_SCRIPT, src],
                    cwd=WORK_DIR, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                    timeout=CHECK_TIMEOUT, env=BUILD_ENV,
                )
                out = proc.stdout.decode("utf-8", "replace")
                rc = proc.returncode
            except subprocess.TimeoutExpired:
                out = "检查超时（%d 秒）" % CHECK_TIMEOUT
                rc = 1
        finally:
            with _check_lock:
                _check_pending -= 1
            try:
                os.remove(src)
            except OSError:
                pass

        errs = []
        pat = re.compile(r"^[^:]+:(\d+):(\d+):\s+(fatal error|error|warning):\s*(.*)$")
        for line in out.splitlines():
            m = pat.match(line.strip())
            if m:
                errs.append({"line": int(m.group(1)), "col": int(m.group(2)),
                             "severity": m.group(3), "msg": m.group(4)[:300]})
            elif "error:" in line and "error:" == line.strip()[:6]:
                errs.append({"line": 0, "col": 0, "severity": "error",
                             "msg": line.strip()[:300]})
        has_error = any(e["severity"] != "warning" for e in errs)
        result = {
            "ok": rc == 0 and not has_error,
            "errors": errs[:20],
            "ms": int((time.time() - started) * 1000),
            "cached": False,
            "log": out.replace(src, "main.cpp")[-2000:],
        }
        with _check_cache_lock:
            if len(_check_cache) > 300:
                _check_cache.clear()
            _check_cache[digest] = (now, result)
        self._send(200, result)

    def do_POST(self):
        if self.path == "/check":
            self.handle_check()
            return
        if self.path != "/compile":
            self._send(404, {"error": "not found"})
            return
        ip = self.headers.get("x-real-ip") or self.client_address[0]
        if not allow(ip):
            self._send(429, {"error": "编译请求太频繁，请稍后再试"})
            return
        try:
            length = int(self.headers.get("content-length", "0"))
        except ValueError:
            length = 0
        if length <= 0 or length > MAX_CODE + 4096:
            self._send(400, {"error": "请求体过大或为空"})
            return
        try:
            payload = json.loads(self.rfile.read(length).decode("utf-8"))
            code = payload.get("code", "")
            mode = payload.get("mode")
            if mode not in ("simd", "scalar", "legacy"):
                mode = "simd" if payload.get("simd", True) is not False else "scalar"
        except Exception as e:
            self._send(400, {"error": "JSON 解析失败: %s" % e})
            return
        if not isinstance(code, str) or len(code) > MAX_CODE:
            self._send(400, {"error": "代码为空或超过 64KB"})
            return
        if "int main" not in code and "main(" not in code:
            self._send(400, {"error": "代码中需要包含 main()"})
            return
        bad = sanitize(code)
        if bad:
            self._send(400, {"error": bad})
            return

        digest = hashlib.sha256(("v2|" + code + "|" + mode).encode("utf-8")).hexdigest()[:24]
        js_name = digest + ".js"
        wasm_name = digest + ".wasm"
        js_path = os.path.join(CACHE_DIR, js_name)
        wasm_path = os.path.join(CACHE_DIR, wasm_name)
        if os.path.exists(js_path) and os.path.exists(wasm_path):
            self._send(200, {"js": "/new/api/build/" + js_name,
                             "wasm": "/new/api/build/" + wasm_name,
                             "cached": True, "ms": 0})
            return

        src = "/tmp/pa2d-%s.cpp" % digest
        out_js = "/tmp/pa2d-%s.js" % digest
        global _pending
        with _pending_lock:
            if _pending >= 3:
                self._send(429, {"error": "编译队列已满，请稍后再试"})
                return
            _pending += 1
        started = time.time()
        try:
            with _compile_lock:
                with open(src, "w", encoding="utf-8") as f:
                    f.write(code)
                try:
                    os.chmod(src, 0o644)  # 编译器以 nobody 运行
                except OSError:
                    pass
                try:
                    proc = subprocess.run(
                        SETPRIV + ["/bin/bash", BUILD_SCRIPT, src, out_js, mode],
                        cwd=WORK_DIR, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                        timeout=COMPILE_TIMEOUT, env=BUILD_ENV,
                    )
                    out = proc.stdout.decode("utf-8", "replace")
                    ok = proc.returncode == 0 and os.path.exists(out_js)
                except subprocess.TimeoutExpired:
                    out = "编译超时（%d 秒）" % COMPILE_TIMEOUT
                    ok = False
        finally:
            with _pending_lock:
                _pending -= 1
        ms = int((time.time() - started) * 1000)

        if not ok:
            self._send(400, {"error": "编译失败", "log": out[-4000:]})
            return

        try:
            with open(out_js, "rb") as f:
                js_bytes = f.read()
            with open(out_js.replace(".js", ".wasm"), "rb") as f:
                wasm_bytes = f.read()
            with open(js_path, "wb") as f:
                f.write(js_bytes)
            with open(wasm_path, "wb") as f:
                f.write(wasm_bytes)
        finally:
            for p in (src, out_js, out_js.replace(".js", ".wasm")):
                try:
                    os.remove(p)
                except OSError:
                    pass

        self._send(200, {"js": "/new/api/build/" + js_name,
                         "wasm": "/new/api/build/" + wasm_name,
                         "cached": False, "ms": ms, "log": out[-2000:]})


if __name__ == "__main__":
    ThreadingHTTPServer(("127.0.0.1", 8199), Handler).serve_forever()