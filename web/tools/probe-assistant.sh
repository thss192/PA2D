#!/bin/bash
ask() {
  echo "=============================================================="
  echo "Q: $1"
  echo "--------------------------------------------------------------"
  python3 /tmp/remote-chat-ask.py "$1" | tail -n +2 | head -c 1400
  echo
}
ask "PA2D 这个库的渲染原理是什么？它是怎么把图形画到屏幕上的？"
ask "PA2D 有哪些绘图接口？请按类别列出来，不要写代码。"
ask "Window 和 Canvas 是什么关系？render() 做了什么？"
ask "Style 里的 radius、edges、arc 分别控制什么？"