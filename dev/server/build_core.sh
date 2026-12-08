#!/bin/bash
set -e
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
cd /opt/pa2d-web
rm -rf obj && mkdir -p obj
FLAGS="-O2 -msimd128 -std=c++17 -include cstddef -include win32_types.h -I wasm/compat -I simde -I pa2d/include -I pa2d/src -Wno-unknown-pragmas"
i=0
for f in $(find pa2d/src wasm/platform -name "*.cpp" | sort); do
  i=$((i + 1))
  o="obj/$(echo "$f" | tr "/" "_").o"
  em++ $FLAGS -c "$f" -o "$o" &
  if [ $((i % 2)) -eq 0 ]; then wait; fi
done
wait
if ls obj/*.o >/dev/null 2>&1; then
  ar rcs libpa2d.a obj/*.o
  echo "BUILD_OK $(ls obj/*.o | wc -l)"
else
  echo BUILD_FAIL
  exit 1
fi
