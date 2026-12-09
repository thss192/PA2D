// PA2D 本地服务器
//
//   静态站点 + 编译服务，一个进程搞定：
//     GET  /*                 站点文件（带 COOP/COEP，SharedArrayBuffer 需要）
//     POST /api/compile       {code, mode} -> {js, wasm, ms, cached}
//     POST /api/check         {code}       -> {ok} 或 {ok:false, errors:[...]}
//     GET  /api/build/<file>  编译产物
//
// 编译靠调用 dev/wasm/build.ps1（和命令行构建同一份实现），
// 所以这里的 em++ 参数不会和构建脚本漂移。
//
// 用法： node serve.js <端口> <站点根目录>
const http = require('http');
const fs = require('fs');
const path = require('path');
const os = require('os');
const crypto = require('crypto');
const { spawn } = require('child_process');

const port = Number(process.argv[2] || 8099);
const root = path.resolve(process.argv[3] || '.');

// serve.js 在 <repo>/dev/tools/ 下
const repo = path.resolve(__dirname, '..', '..');
const buildScript = path.join(repo, 'dev', 'wasm', 'build.ps1');
const cacheDir = path.join(os.tmpdir(), 'pa2d-local-build');
const objCache = path.join(cacheDir, 'obj');   // 核心源的对象缓存：让每次编译从 15 秒降到 2 秒
fs.mkdirSync(cacheDir, { recursive: true });

const MIME = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.mjs': 'text/javascript; charset=utf-8',
  '.wasm': 'application/wasm',
  '.css': 'text/css; charset=utf-8',
  '.json': 'application/json',
  '.txt': 'text/plain; charset=utf-8',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.gif': 'image/gif',
  '.svg': 'image/svg+xml',
  '.ttf': 'font/ttf',
  '.ico': 'image/x-icon',
};

// 跨源隔离：SharedArrayBuffer 的前提。缺了这两个头，页面会白屏。
const ISOLATION = {
  'cross-origin-opener-policy': 'same-origin',
  'cross-origin-embedder-policy': 'require-corp',
};

function sendJson(res, code, obj) {
  const body = JSON.stringify(obj);
  res.writeHead(code, { 'content-type': 'application/json; charset=utf-8', ...ISOLATION });
  res.end(body);
}

function readBody(req, limit = 512 * 1024) {
  return new Promise((resolve, reject) => {
    let size = 0;
    const chunks = [];
    req.on('data', (c) => {
      size += c.length;
      if (size > limit) { reject(new Error('请求体过大')); req.destroy(); return; }
      chunks.push(c);
    });
    req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
    req.on('error', reject);
  });
}

// 一次只跑一个编译：em++ 会吃满 CPU，并发没有收益还会互相抢
let queue = Promise.resolve();
function serialize(fn) {
  const run = queue.then(fn, fn);
  queue = run.catch(() => {});
  return run;
}

function runBuild(args, timeoutMs = 180000) {
  return new Promise((resolve) => {
    const started = Date.now();
    const child = spawn('powershell', [
      '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', buildScript, ...args,
    ], { cwd: repo, windowsHide: true });

    let out = '';
    child.stdout.on('data', (d) => (out += d.toString()));
    child.stderr.on('data', (d) => (out += d.toString()));

    const timer = setTimeout(() => { child.kill(); }, timeoutMs);
    child.on('close', (code) => {
      clearTimeout(timer);
      resolve({ code, out, ms: Date.now() - started });
    });
    child.on('error', (e) => {
      clearTimeout(timer);
      resolve({ code: -1, out: String(e), ms: Date.now() - started });
    });
  });
}

// "path:line:col: error: message" / "error: message"
function parseErrors(log) {
  const errors = [];
  for (const line of log.split(/\r?\n/)) {
    const m = line.match(/^(.*?):(\d+):(\d+):\s*(?:fatal )?error:\s*(.+)$/);
    if (m) {
      errors.push({ file: path.basename(m[1]), line: +m[2], col: +m[3], message: m[4] });
      continue;
    }
    const m2 = line.match(/^(?:fatal )?error:\s*(.+)$/);
    if (m2) errors.push({ file: '', line: 0, col: 0, message: m2[1] });
  }
  return errors;
}

function modeArgs(mode) {
  if (mode === 'legacy') return ['-Legacy'];
  if (mode === 'scalar') return ['-Scalar'];
  return [];
}

async function handleCompile(req, res) {
  let body;
  try { body = JSON.parse(await readBody(req)); } catch { return sendJson(res, 400, { error: '请求格式不对' }); }

  const code = String(body.code || '');
  const mode = String(body.mode || 'simd');
  if (!code.trim()) return sendJson(res, 400, { error: '代码是空的' });
  if (code.length > 400 * 1024) return sendJson(res, 413, { error: '代码太长' });

  const hash = crypto.createHash('sha256').update(mode + '|' + code).digest('hex').slice(0, 16);
  const outJs = path.join(cacheDir, hash + '.js');
  const outWasm = path.join(cacheDir, hash + '.wasm');

  if (fs.existsSync(outJs) && fs.existsSync(outWasm)) {
    return sendJson(res, 200, { js: '/api/build/' + hash + '.js', wasm: '/api/build/' + hash + '.wasm', cached: true, ms: 0 });
  }

  const srcPath = path.join(cacheDir, hash + '.cpp');
  fs.writeFileSync(srcPath, code, 'utf8');

  const r = await serialize(() => runBuild(['-Src', srcPath, '-Out', outJs, '-Cache', objCache, ...modeArgs(mode)]));

  if (r.code !== 0 || !fs.existsSync(outJs) || !fs.existsSync(outWasm)) {
    return sendJson(res, 500, {
      error: '编译失败',
      log: r.out.split(/\r?\n/).slice(-40).join('\n'),
      ms: r.ms,
    });
  }

  sendJson(res, 200, { js: '/api/build/' + hash + '.js', wasm: '/api/build/' + hash + '.wasm', cached: false, ms: r.ms });
}

async function handleCheck(req, res) {
  let body;
  try { body = JSON.parse(await readBody(req)); } catch { return sendJson(res, 400, { error: '请求格式不对' }); }

  const code = String(body.code || '');
  if (!code.trim()) return sendJson(res, 200, { ok: true });

  const hash = crypto.createHash('sha256').update('check|' + code).digest('hex').slice(0, 16);
  const srcPath = path.join(cacheDir, 'chk-' + hash + '.cpp');
  fs.writeFileSync(srcPath, code, 'utf8');

  const r = await serialize(() => runBuild(['-Src', srcPath, '-Check'], 120000));
  const errors = parseErrors(r.out);

  if (r.code === 0) return sendJson(res, 200, { ok: true });
  sendJson(res, 200, { ok: false, errors, log: r.out.split(/\r?\n/).slice(-40).join('\n'), ms: r.ms });
}

function serveFile(res, file, extra = {}) {
  fs.readFile(file, (err, data) => {
    if (err) {
      res.writeHead(404, { 'content-type': 'text/plain; charset=utf-8', ...ISOLATION });
      return res.end('not found');
    }
    res.writeHead(200, {
      'content-type': MIME[path.extname(file)] || 'application/octet-stream',
      'cache-control': 'no-store',
      ...ISOLATION,
      ...extra,
    });
    res.end(data);
  });
}

http.createServer((req, res) => {
  const url = decodeURIComponent((req.url || '/').split('?')[0]);

  if (req.method === 'POST' && url === '/api/compile') return handleCompile(req, res);
  if (req.method === 'POST' && url === '/api/check') return handleCheck(req, res);

  if (url.startsWith('/api/build/')) {
    const name = path.basename(url.slice('/api/build/'.length));
    if (!/^[0-9a-f]+\.(js|wasm)$/.test(name)) { res.writeHead(400); return res.end(); }
    return serveFile(res, path.join(cacheDir, name));
  }
  if (url.startsWith('/api/')) { res.writeHead(404); return res.end('no such api'); }

  let p = url;
  if (p.endsWith('/')) p += 'index.html';
  const file = path.join(root, p);
  if (!file.startsWith(root)) { res.writeHead(403); return res.end(); }
  serveFile(res, file);
}).listen(port, () => {
  console.log(`serving ${root}`);
  console.log(`        http://127.0.0.1:${port}/`);
  console.log(`compile  http://127.0.0.1:${port}/api/compile  (via dev/wasm/build.ps1)`);
});