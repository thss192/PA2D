#!/bin/bash
set -x
cd /opt/pa2d-web2
for m in simd scalar legacy; do
  bash build_core.sh "$m" || exit 1
done
echo ALL_DONE