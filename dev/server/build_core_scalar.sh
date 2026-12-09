#!/bin/bash
# 标量版核心库（无 -msimd128），给不支持 WASM SIMD 的旧浏览器兜�?set -e
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
export EM_CACHE=/opt/emsdk/upstream/emscripten/cache
cd /opt/pa2d-web
rm -rf obj-scalar && mkdir -p obj-scalar
FLAGS="-O2 -std=c++17 -include cstddef -include win32_types.h -I pa2d/src/platform/web -I simde -I pa2d/include -I pa2d/src -Wno-unknown-pragmas"
i=0
for f in $(ls pa2d/src/*.cpp pa2d/src/draw/*.cpp pa2d/src/geometry/*.cpp pa2d/src/internal/*.cpp pa2d/src/platform/web/*.cpp | sort); do
  i=$((i + 1))
  o="obj-scalar/$(echo "$f" | tr "/" "_").o"
  em++ $FLAGS -c "$f" -o "$o" &
  if [ $((i % 2)) -eq 0 ]; then wait; fi
done
wait
if ls obj-scalar/*.o >/dev/null 2>&1; then
  emar rcs libpa2d-scalar.a obj-scalar/*.o
  echo "BUILD_OK $(ls obj-scalar/*.o | wc -l)"
else
  echo BUILD_FAIL
  exit 1
fi