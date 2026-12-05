#!/usr/bin/env python3
"""Edit the deployed game source and compile the model's replacement."""
import json
import re
import time
import urllib.request

CODE_PATH = "/home/prismarch/new/assets/game-src.txt"
PROMPT = "在我现在这段打砖块代码里加一个暂停功能：按 P 暂停/继续，暂停时画面中央显示“已暂停”。给我修改后的完整代码。"

code = open(CODE_PATH, encoding="utf-8").read()

req = urllib.request.Request(
    "http://127.0.0.1:8199/chat",
    data=json.dumps({
        "messages": [{"role": "user", "content": PROMPT}],
        "code": code,
    }).encode(),
    headers={"content-type": "application/json"},
)
out = []
with urllib.request.urlopen(req, timeout=180) as resp:
    for line in resp:
        if line.startswith(b"data: "):
            chunk = line[6:].strip()
            if not chunk or chunk == b"[DONE]":
                continue
            try:
                delta = json.loads(chunk.decode())["choices"][0]["delta"].get("content")
            except Exception:
                continue
            if delta:
                out.append(delta)
text = "".join(out)
m = re.search(r"```(?:cpp|c\+\+)?\s*\n(.*?)```", text, re.S)
new_code = m.group(1) if m else text
print("reply_chars", len(text), "code_lines", new_code.count("\n") + 1)

time.sleep(6)
req = urllib.request.Request(
    "http://127.0.0.1:8199/compile",
    data=json.dumps({"code": new_code}).encode(),
    headers={"content-type": "application/json"},
)
try:
    with urllib.request.urlopen(req, timeout=180) as resp:
        res = json.loads(resp.read().decode())
        print("compile OK", res.get("ms"), "ms")
        print("has_pause", "pause" in new_code.lower() or "已暂停" in new_code)
except urllib.error.HTTPError as e:
    err = json.loads(e.read().decode())
    print("compile FAIL", (err.get("log") or "")[:280].replace("\n", " | "))