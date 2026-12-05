#!/bin/bash
for i in 1 2 3 4 5 6; do
  cat > /tmp/p$i.json <<EOF
{"code":"#include <pa2d.h>\nusing namespace pa2d;\nint main(){ Window w(200,200,\"T$i\"); return 0; }"}
EOF
done
for i in 1 2 3 4 5 6; do
  curl -s -o /tmp/r$i.out -w "%{http_code} " -X POST -H 'content-type: application/json' --data @/tmp/p$i.json http://127.0.0.1:8199/compile &
done
wait
echo
for i in 1 2 3 4 5 6; do head -c 120 /tmp/r$i.out; echo; done
systemctl is-active pa2d-compile