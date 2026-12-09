#!/bin/bash
# 用 PASDK-dsh 的新源码重建 Web 端静态库（simd / scalar / legacy）。
# 用法：bash build_core.sh <simd|scalar|legacy>
set -e
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
BASE=/opt/pa2d-web2
cd "$BASE"

MODE="${1:-simd}"
case "$MODE" in
  scalar) SIMD="";              LIB=libpa2d-scalar.a; ASYNC="" ;;
  legacy) SIMD="";              LIB=libpa2d-legacy.a; ASYNC="-DPA2D_LEGACY=1" ;;
  *)      SIMD="-msimd128";     LIB=libpa2d.a;        ASYNC="" ;;
esac

# 源文件按目录取，与 pa2d/CMakeLists.txt 完全一致 —— 新增文件不需要改这里。
SRCS="$(ls pa2d/src/*.cpp pa2d/src/draw/*.cpp pa2d/src/geometry/*.cpp \
           pa2d/src/internal/*.cpp pa2d/src/platform/web/*.cpp 2>/dev/null | sort)"

FLAGS="-O2 $SIMD $ASYNC -std=c++17 -include cstddef -include win32_types.h \
-I compat -I pa2d/src/platform/web -I /opt/pa2d-web/simde -I pa2d/include -I pa2d/src \
-DPA2D_TEXT_ENCODING_DEFAULT_UTF8 -Wno-unknown-pragmas"

rm -rf "obj-$MODE" && mkdir -p "obj-$MODE"
i=0
for f in $SRCS; do
  i=$((i + 1))
  o="obj-$MODE/$(echo "$f" | sed 's#/#_#g; s#\.cpp$#.o#')"
  em++ $FLAGS -c "$f" -o "$o" &
  if [ $((i % 2)) -eq 0 ]; then wait; fi
done
wait
if ls "obj-$MODE"/*.o >/dev/null 2>&1; then
  emar rcs "$LIB" "obj-$MODE"/*.o
  echo "BUILD_OK $MODE $(ls obj-$MODE/*.o | wc -l) -> $LIB"
else
  echo "BUILD_FAIL $MODE"
  exit 1
fi