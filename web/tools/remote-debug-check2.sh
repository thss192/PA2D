#!/bin/bash
set -u
printf '#include <pa2d.h>\nint main(){return 0;}\n' > /tmp/probe600.cpp
chmod 600 /tmp/probe600.cpp
echo "=== 600 root file ==="
setpriv --reuid=65534 --regid=65534 --clear-groups env HOME=/tmp EM_CONFIG=/opt/emsdk/.emscripten bash /opt/pa2d-web/check_user.sh /tmp/probe600.cpp 2>&1 | head -4
chmod 644 /tmp/probe600.cpp
echo "=== 644 ==="
setpriv --reuid=65534 --regid=65534 --clear-groups env HOME=/tmp EM_CONFIG=/opt/emsdk/.emscripten bash /opt/pa2d-web/check_user.sh /tmp/probe600.cpp 2>&1 | head -4
echo "=== umask of service ==="
systemctl show pa2d-compile -p UMask