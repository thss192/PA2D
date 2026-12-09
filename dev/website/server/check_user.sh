#!/bin/bash
# check_user.sh <source.cpp> —— 只做语法检查，不链接。
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
export EM_CACHE=/opt/emsdk/upstream/emscripten/cache
cd /opt/pa2d-web2 || exit 1
em++ -std=c++17 -fsyntax-only -O0 -msimd128 \
  -include cstddef -include win32_types.h \
  -I /opt/pa2d-web2/compat -I /opt/pa2d-web2/pa2d/src/platform/web -I /opt/pa2d-web/simde \
  -I /opt/pa2d-web2/pa2d/include -DPA2D_TEXT_ENCODING_DEFAULT_UTF8 \
  "$1" 2>&1