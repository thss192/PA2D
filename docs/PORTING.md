# PA2D 平台能力矩阵（桌面 vs Web）

> 本文按 `pa2d/src/platform/web/*.cpp` 与实际代码逐条核对，不是从文档推断的。
> 桌面 = Win32 + GDI+；Web = Emscripten + Canvas2D。

## 一句话结论

**用 `Loop` + `Canvas` 写的代码，两端行为一致。**
差异只剩下文字编码默认值、字体光栅化实现、图片必须预登记这三件，且都已在下表列明。

## 一、完全一致

| 类别 | 内容 |
|---|---|
| 基础类型 | `Color`、`Style`、`Buffer`、全部几何类型 |
| Canvas 绘制 | `rect` `circle` `ellipse` `triangle` `sector` `line` `polyline` `polygon` |
| 混合模式 | 6 种 blend + `blit` `crop` `resize` `rotated` `scaled` `transformed` |
| 文本绘制 | `text` `textCentered` `textInRect` `textFitRect` —— **排版（换行/居中/自适应字号）由同一份跨平台代码决定**，仅字形光栅化不同 |
| **主循环** | `Loop`：`next()` `present()` `close()` `setFps()` `delta()` `width()` `height()` |
| **输入** | `Input`：`keyDown` `keyPressed` `mouseDown` `mouseX` `mouseY` `mouseInView` |

像素一致性：640×480 静态场景下 921,600 个通道中仅 4 个差 1/255（`rcp_ps` 近似差异）。

## 二、仍需注意的差异

| 项 | 桌面端 | Web 端 | 建议 |
|---|---|---|---|
| `getTextEncoding()` 默认值 | **ANSI**（中文 Windows = GBK） | **UTF-8** | 两端都显式 `setTextEncoding()` |
| `setTextAntialias()` | 生效 | **不生效**（Canvas2D 始终抗锯齿），首次调用在控制台提示 | 不要依赖关闭抗锯齿 |
| 字体匹配 | GDI+ 按家族名精确匹配 | CSS `font-family`，自动追加 `"Microsoft YaHei", "PingFang SC", sans-serif` | — |
| 键盘焦点语义 | 读系统级按键状态，**窗口失焦仍有效** | 仅画布获得焦点时有效 | 需要"暂停"时自己判断焦点 |
| 帧率上限 | `setFps(0)` 可跑到上千 fps | 受页面刷新率约束（通常 60Hz） | 建议两端都 `setFps(60)` |
| `loadImage(path)` | 任意本地路径 | **仅限启动时登记的资产**，且只匹配完整 URL 或文件名 | 见第四节 |

## 三、桌面专属（`Window` 才有的能力）

`Loop` 不提供、Web 端也没有这些——不是"不支持"，是这一层根本不存在于协议的可移植部分：

- 菜单（`createMenu` / `appendMenuItem` …）
- 窗口位置、最大化/最小化、置顶、边框、全屏切换
- 光标样式、窗口图标、鼠标捕获
- 剪贴板（文本 / 文件列表）、文件拖放
- 多窗口、DPI 查询

需要这些时直接用 `Window`，但那样的代码只在桌面端编译。

## 四、图片加载

| 方式 | 桌面端 | Web 端 |
|---|---|---|
| `loadImage("任意路径.png")` | ✅ | ⚠️ 仅启动时登记过的资产 |
| `loadImage(resourceID)` | ✅ | ❌ 无资源系统 |
| 内存加载 | ✅ | ❌ 未实现 |
| 支持格式 | WIC（PNG/JPEG/GIF/BMP/TIFF…） | 浏览器解码（PNG/JPEG/GIF/WebP/BMP） |

Web 端资产在启动时通过 `assets` 数组登记，运行时按**完整 URL** 或**文件名**查找：

```js
startPlayground({ canvas, assets: ['./img/cat.png', './img/bg.jpg'], ... })
```

```cpp
loadImage("cat.png");     // ✅ 命中文件名
loadImage("img/cat.png"); // ❌ 既不是完整 URL，也不是文件名
```

浏览器不允许读任意本地文件（安全模型），需要用户选文件时走 `<input type=file>`。

## 五、写可移植代码的检查清单

1. 用 `Loop` 而不是 `Window`；
2. `Loop loop(w, h, "标题"); while (loop.next()) { …; loop.present(canvas); }`
3. 动画按 `loop.delta()` 推进，不要按帧数；
4. 中文：显式 `setTextEncoding()`，别依赖两端不同的默认值；
5. 想要稳定手感：`loop.setFps(60)`（Web 端再高也没用）；
6. 图片：Web 端必须预登记，且只传文件名；
7. 不要依赖 `setTextAntialias(false)`；
8. 不用菜单/光标/图标/剪贴板/拖放——那些只有桌面有。