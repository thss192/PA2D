#!/bin/bash
curl -s http://127.0.0.1:8199/memory | head -c 1600
echo
cd /opt/pa2d-web || exit 1
python3 - <<'PY'
import memory
print('--- context for "win.render 分号 编译错误" ---')
print(memory.context_block('win.render 分号 编译错误', 3))
print('--- count ---')
print(memory.count())
PY