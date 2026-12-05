#!/usr/bin/env python3
"""Ask the deployed assistant for three programs and compile each one."""
import json
import re
import sys
import time
import urllib.request

TASKS = [
    "写一个 800x600 的窗口：深色背景，中间一张圆角卡片，卡片里有一行居中的标题文字和一行副标题，窗口标题叫 Card。只给代码。",
    "写一个 800x600 的弹球：球碰到四边反弹，方向键左右移动底部挡板，空格暂停/继续，左上角显示 FPS 无关的帧计数。只给代码。",
    "写一个 640x480 的窗口，用 loadImage 加载 prism.png，让它在窗口里绕中心旋转，背景深色。只给代码。",
]


def post(path, payload, timeout=150):
    req = urllib.request.Request(
        "http://127.0.0.1:8199" + path,
        data=json.dumps(payload).encode(),
        headers={"content-type": "application/json"},
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            return resp.status, json.loads(resp.read().decode())
    except urllib.error.HTTPError as e:
        return e.code, json.loads(e.read().decode() or "{}")


def ask(prompt):
    req = urllib.request.Request(
        "http://127.0.0.1:8199/chat",
        data=json.dumps({"messages": [{"role": "user", "content": prompt}]}).encode(),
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
    return "".join(out)


def main():
    ok = 0
    for i, task in enumerate(TASKS, 1):
        text = ask(task)
        m = re.search(r"```(?:cpp|c\+\+)?\s*\n(.*?)```", text, re.S)
        code = m.group(1) if m else text
        status, res = post("/compile", {"code": code})
        good = status == 200
        ok += 1 if good else 0
        print("task%d %s lines=%d" % (i, "OK" if good else "FAIL", code.count("\n") + 1))
        if not good:
            log = (res.get("log") or res.get("error") or "")[:300]
            print("   ", log.replace("\n", " | "))
        time.sleep(6)
    print("passed %d/%d" % (ok, len(TASKS)))


if __name__ == "__main__":
    main()