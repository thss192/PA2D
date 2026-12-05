#!/usr/bin/env python3
"""Compile three spellings of a rounded-fill rect to find the legal one."""
import json
import urllib.request

HEAD = '#include <pa2d.h>\nusing namespace pa2d;\nint main() {\n    Window win(200, 200, "t");\n    Canvas canvas(200, 200, 0xFF000000);\n    win.show();\n    while (!win.isClosed()) {\n        canvas.clear(0xFF000000);\n'
TAIL = '        win.render(canvas);\n    }\n}\n'

VARIANTS = {
    "A literal.radius": '        canvas.rect(10, 10, 50, 50, 0xFF6EE7F9_fill.radius(8));\n',
    "B Style().fill.radius": '        canvas.rect(10, 10, 50, 50, Style().fill(0xFF6EE7F9).radius(8));\n',
    "C literal only": '        canvas.rect(10, 10, 50, 50, 0xFF6EE7F9_fill);\n',
    "D literal+2_r": '        canvas.rect(10, 10, 50, 50, 0xFF6EE7F9_fill + 8.0_r);\n',
}

for name, body in VARIANTS.items():
    req = urllib.request.Request(
        "http://127.0.0.1:8199/compile",
        data=json.dumps({"code": HEAD + body + TAIL}).encode(),
        headers={"content-type": "application/json"},
    )
    try:
        with urllib.request.urlopen(req, timeout=120) as resp:
            res = json.loads(resp.read().decode())
            print(name, "OK")
    except urllib.error.HTTPError as e:
        err = json.loads(e.read().decode())
        first = err.get("log", "").split("\n")[0][:180]
        print(name, "FAIL", first)