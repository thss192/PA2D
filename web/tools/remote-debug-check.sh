#!/bin/bash
set -u
ls -ld /opt/pa2d-web /opt/pa2d-web/wasm /opt/pa2d-web/wasm/compat
ls -l /opt/pa2d-web/wasm/compat | head
f=$(ls -t /tmp/pa2d-check-*.cpp 2>/dev/null | head -1)
echo "FILE=$f"
if [ -z "$f" ]; then
  printf '#include <pa2d.h>\nint main(){return 0;}\n' > /tmp/probe.cpp
  chmod 644 /tmp/probe.cpp
  f=/tmp/probe.cpp
fi
echo "--- as nobody ---"
setpriv --reuid=65534 --regid=65534 --clear-groups env HOME=/tmp EM_CONFIG=/opt/emsdk/.emscripten bash /opt/pa2d-web/check_user.sh "$f" 2>&1 | head -6
echo "--- stat as nobody ---"
setpriv --reuid=65534 --regid=65534 --clear-groups stat /opt/pa2d-web/wasm/compat 2>&1 | head -3