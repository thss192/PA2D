#!/bin/bash
# 兼容模式核心库：�?SIMD + PA2D_LEGACY（给没有 SharedArrayBuffer 的浏览器兜底�?set -e
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
export EM_CACHE=/opt/emsdk/upstream/emscripten/cache
cd /opt/pa2d-web
rm -rf obj-legacy && mkdir -p obj-legacy
FLAGS="-O2 -std=c++17 -include cstddef -include win32_types.h -DPA2D_LEGACY=1 -I pa2d/src/platform/web -I simde -I pa2d/include -I pa2d/src -Wno-unknown-pragmas"
i=0
for f in $(ls pa2d/src/*.cpp pa2d/src/draw/*.cpp pa2d/src/geometry/*.cpp pa2d/src/internal/*.cpp pa2d/src/platform/web/*.cpp | sort); do
  i=$((i + 1))
  o="obj-legacy/$(echo "$f" | tr "/" "_").o"
  em++ $FLAGS -c "$f" -o "$o" &
  if [ $((i % 2)) -eq 0 ]; then wait; fi
done
wait
if ls obj-legacy/*.o >/dev/null 2>&1; then
  emar rcs libpa2d-legacy.a obj-legacy/*.o
  echo "BUILD_OK $(ls obj-legacy/*.o | wc -l)"
else
  echo BUILD_FAIL
  exit 1
fi