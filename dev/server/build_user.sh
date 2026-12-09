#!/bin/bash
# build_user.sh <source.cpp> <out.js> [simd|scalar|legacy]
set -e
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
export EM_CACHE=/opt/emsdk/upstream/emscripten/cache
cd /opt/pa2d-web
SRC="$1"
OUT="$2"
MODE="${3:-simd}"
if [ "$MODE" = "scalar" ]; then
  SIMD_FLAG=""
  LIB="libpa2d-scalar.a"
  ASYNC_FLAGS=""
elif [ "$MODE" = "legacy" ]; then
  SIMD_FLAG=""
  LIB="libpa2d-legacy.a"
  ASYNC_FLAGS="-DPA2D_LEGACY=1 -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=131072 -sMIN_CHROME_VERSION=85 -sMIN_SAFARI_VERSION=150000"
else
  SIMD_FLAG="-msimd128"
  LIB="libpa2d.a"
  ASYNC_FLAGS=""
fi
em++ -O2 $SIMD_FLAG $ASYNC_FLAGS -std=c++17 -include cstddef -include win32_types.h \
  -I /opt/pa2d-web/pa2d/src/platform/web -I /opt/pa2d-web/simde -I /opt/pa2d-web/pa2d/include \
  "$SRC" "$LIB" -o "$OUT" \
  -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4MB \
  -sEXIT_RUNTIME=0 -sINVOKE_RUN=0 \
  -sEXPORTED_FUNCTIONS="['_main','_malloc','_free']"