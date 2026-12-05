#!/bin/bash
echo "--- broken compile ---"
curl -s -X POST -H 'content-type: application/json' --data @/tmp/check-bad.json http://127.0.0.1:8199/compile | head -c 200
echo
sleep 9
echo "--- good compile ---"
curl -s -X POST -H 'content-type: application/json' --data @/tmp/check-good.json http://127.0.0.1:8199/compile | head -c 200
echo
sleep 9
echo "--- memory ---"
curl -s http://127.0.0.1:8199/memory | python3 -c "import json,sys; d=json.load(sys.stdin); print(d['count']); [print('-', i['kind'], i['summary']) for i in d['recent']]"