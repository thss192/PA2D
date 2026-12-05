# PA2D 平台能力矩阵（桌面 vs Web）

> 本文由 `wasm/platform/*.cpp` 逐函数核对生成，不是从文档推断的。
> 桌面 = Win32 + GDI+；Web = Emscripten + Canvas2D。

## 一句话结论

**绘图核心完全一致，窗口与文件能力有差异。**
同一份 C++ 源码在两端编译，绘制结果像素级一致；但凡是涉及「窗口系统」「文件系统」的调用，Web 端要么语义不同，要么不支持。

---

## 一、完全一致（同一份源码，像素级相同）

这些是 PA2D 的本体，两端共用同一份 `pa2d/src`：

| 类别 | 内容 |
|---|---|
| 基础类型 | `Color`、`Style`、`Buffer`、`Point`/`Rect`/`Circle`… 几何类型 |
| Canvas 绘制 | `rect` `circle` `ellipse` `triangle` `sector` `line` `polyline` `polygon` |
| 混合模式 | `alphaBlend` `addBlend` `multiplyBlend` `screenBlend` `overlayBlend` `destAlphaBlend` `blend` |
| 图像操作 | `crop` `blit` `resize` `rotated` `scaled` `transformed` `drawRotated` `drawScaled` |
| 样式 | 透明度、抗锯齿、圆角、填充/描边、`arc`/`no_edges` 等扇形控制 |
| 文本绘制 | `text` `textCentered` `textInRect` `textFitRect`（**渲染实现不同，但调用方式一致**） |

像素一致性：640×480 静态场景下，**921,600 个通道中仅 4 个差 1/255**（`rcp_ps` 近似造成的舍入差异）。

---

## 二、能用，但行为不同（不要假设一致）

| 项 | 桌面端 | Web 端 |
|---|---|---|
| `getTextEncoding()` 默认值 | **ANSI**（中文 Windows 即 GBK） | **UTF-8** |
| `setTextAntialias()` | 生效 | **不生效**（Canvas2D 始终抗锯齿），首次调用在控制台提示 |
| `isOpen()` / `isClosed()` | 构造后 `isOpen()==true`（HWND 已创建，只是未显示） | `show()` 之后才为 `true` |
| `Window` 拷贝构造 | **新建一个真实的第二个窗口** | 浅拷贝，不新建窗口 |
| `maximize()` / `minimize()` / `restore()` / `isMaximized()` | 真实窗口状态 | 只更新标志位，不改变浏览器窗口 |
| `setFullscreen()` | 真全屏 | 只改画布尺寸与标志 |
| `getScreenSize()` / `getWorkAreaSize()` | 真实分辨率 | 硬编码 `1280×720` |
| `getDpiScale()` | 真实 DPI 缩放 | 恒 `1.0` |
| `getGlobalMousePosition()` | 屏幕坐标 | **画布内坐标** |
| 字体匹配 | GDI+ 按家族名精确匹配 | CSS `font-family`，自动追加 `"Microsoft YaHei", "PingFang SC", sans-serif` 回退 |

> ⚠️ **`getTextEncoding()` 默认值不同**是最容易踩的一条：同一份源码、同一串中文字面量，桌面端按 GBK 解析，Web 端按 UTF-8 解析。要么两端都显式调用 `setTextEncoding()`，要么保证源文件编码与目标平台默认值一致。

---

## 三、不支持（调用会返回空值，并在控制台打印一次警告）

| API | Web 端行为 |
|---|---|
| `createMenu()` / `createPopupMenu()` | 返回 **`nullptr`** + 警告（web 没有原生菜单栏，请用页面按钮） |
| `setMenu` / `appendMenuItem` / `appendMenuSeparator` / `appendMenuPopup` / `destroyMenu` | no-op |
| `setPosition` / `getPosition` | 忽略 / 恒返回 `(0,0)`（位置由页面布局决定） |
| `setCursor` / `setCursorDefault` / `Wait` / `Cross` / `Hand` / `Text` / `setCursorVisibility` / `setCursorPosition` | no-op（可用 CSS `cursor` 替代，尚未接） |
| `setIcon` / `setIconFromResource` | no-op（窗口图标由页面 `<link rel="icon">` 决定） |
| `setMouseCapture` | no-op（事件已局限在 canvas 内） |
| `enableFileDrop` / `onFileDrop` | 不触发（请用 `<input type=file>` 或页面拖放） |
| `getClipboardFiles` / `hasClipboardFiles` / `onClipboardFiles` | 恒空 / `false` |
| `loadImage(int resourceID)` | 恒 `false`（web 没有资源系统） |
| `loadImage(void* data, int)` | 恒 `false`（内存加载未实现） |
| `Window::getHandle()` | 恒 `nullptr` |

**设计约定：不支持的能力必须"可见地失败"。** 返回假句柄（例如非空 HMENU）会让调用方的判空逻辑静默通过，问题会延后到很难排查的位置——这正是本文件存在的原因。

---

## 四、图片加载（最容易踩的一条）

| 方式 | 桌面端 | Web 端 |
|---|---|---|
| `loadImage("任意路径.png")` | ✅ 任意本地/相对路径 | ⚠️ **只能加载启动时登记过的资产** |
| `loadImage(resourceID)` | ✅ | ❌ |
| 内存加载 | ✅ | ❌ |
| 支持格式 | WIC（PNG/JPEG/GIF/BMP/TIFF…） | 浏览器解码（PNG/JPEG/GIF/WebP/BMP，取决于浏览器） |

Web 端的资产在启动时通过 `assets` 数组登记，运行时按**完整 URL** 或**文件名**两个键查找：

```js
startPlayground({ canvas, assets: ['./img/cat.png', './img/bg.jpg'], ... })
```

```cpp
loadImage("cat.png");     // ✅ 命中文件名键
loadImage("img/cat.png"); // ❌ 不是完整 URL，也不是文件名 —— 失败
```

浏览器不允许读取任意本地文件（这是安全模型，不是我们的实现缺陷）。需要用户选文件时，走 `<input type=file>` 或页面拖放，把数据交给页面处理。

---

## 五、版本与 CPU 检测

| 项 | 桌面端 | Web 端 |
|---|---|---|
| `getVersion()` | `PA2D v1.0.0-beta.1 (Build: … ) [Release/Debug]` | `PA2D v1.0.0-beta.1 (Web)` |
| AVX2 要求 | **启动即检测**，不满足弹窗并 `ExitProcess(1)` | 由 JS 探测 WASM SIMD；无 SIMD 时自动改用 `*-scalar` 构建（约慢 25%） |

---

## 六、真实踩坑记录

**首页示例（`hello_window.cpp`）在桌面端会卡死。**

```cpp
Window win(800, 600, "Prism");
Canvas canvas(800, 600, 0xFF0B0C10);
while (!win.isClosed()) { ... win.render(canvas); }   // ← 缺 win.show()
```

- **Web 端**：`render()` 会呈现，能正常跑。
- **桌面端**：窗口创建后是**隐藏**的，没有 `show()` 就永远不可见；`isOpen()` 因 HWND 已存在而恒为 `true`，`isClosed()` 恒为 `false` —— 进入**不可见死循环**，表现为"程序卡住"。

这段代码能编译通过、零警告，所以特别隐蔽。**没有任何 `#ifdef` 能救它**，只能靠写代码时记得 `show()`。

---

## 七、写可移植代码的检查清单

1. `Window` 创建后是否调了 `show()`？
2. 中文字面量：是否显式 `setTextEncoding()`？（不要依赖两端默认值）
3. 是否用了 `createMenu` / `setIcon` / 光标 / 拖放？—— Web 端要另做 UI
4. 是否用 `loadImage(路径)`？—— Web 端需改为预登记资产，且只传文件名
5. 是否依赖 `isOpen()` 在 `show()` 之前就为 `true`？
6. 是否把 `Window` 放进容器或按值传递？（两端语义不同）
7. 是否依赖 `getScreenSize()` 做布局？（Web 端是硬编码值）
8. 动画是否按时间推进而非按帧？（原生 `render()` 无垂直同步，帧率远高于 Web）
