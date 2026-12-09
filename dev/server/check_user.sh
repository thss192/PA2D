#!/bin/bash
# check_user.sh <source.cpp> —— 只做语法检查，不链接。给编辑器做实时预检。
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
export EM_CACHE=/opt/emsdk/upstream/emscripten/cache
cd /opt/pa2d-web || exit 1
em++ -std=c++17 -fsyntax-only -O0 -msimd128 \
  -include cstddef -include win32_types.h \
  -I /opt/pa2d-web/pa2d/src/platform/web -I /opt/pa2d-web/simde -I /opt/pa2d-web/pa2d/include \
  "$1" 2>&1