#!/bin/bash
ask() {
  echo "=============================================================="
  echo "Q: $1"
  echo "--------------------------------------------------------------"
  python3 /tmp/remote-chat-ask.py "$1" | tail -n +2 | head -c 1200
  echo
}
ask "在浏览器里的 PA2D，用 loadImage 加载本地图片应该怎么写？"
ask "PA2D 在 Web 上和 Windows 上有什么不一样？哪些 API 不能用？"
ask "canvas.text 显示中文变成方块或者不显示，可能是什么原因？"