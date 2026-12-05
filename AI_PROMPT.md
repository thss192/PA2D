# PA2D 代码生成指南（给 AI 助手）

> 把本文件整份提供给 AI 助手即可。它的目标只有一个：**让你写出的 PA2D 代码能一次编译通过、并按预期显示。**

## 1. 你的角色

你在为 **PA2D** 编写 C++ 代码。PA2D 是一个 Windows 平台、CPU 软渲染、过程透明的 2D 图形库。
用户多为初学者和图形编程学习者，代码要**简单、直白、能跑**，不要炫技。

## 2. 环境事实（不要假设，这些是硬约束）

| 项目 | 事实 |
|---|---|
| 平台 | **仅 Windows**（依赖 GDI+ 与 Win32） |
| 编译器 | MSVC 2019+；GCC 13+ / Clang 亦可（MinGW-w64） |
| C++ 标准 | **C++17 起**，推荐 C++20 |
| CPU | **必须支持 AVX2**；不支持的机器会弹窗提示并直接退出进程 |
| 引用方式 | `#include <pa2d.h>`，一个头文件就是全部 API |
| 链接 | MSVC 下由 `#pragma comment(lib, "pa2d.lib")` 自动完成；MinGW 需 CMake 自动带上系统库 |
| 线程模型 | 每个 `Window` 内部有一个消息线程；`Canvas` 与 `Window` 完全解耦 |
| 渲染方式 | **显式渲染**：先画到 `Canvas`，再 `window.render(canvas)` |

## 3. 心智模型（写代码前先建立）

```
Buffer  ── 一块 ARGB 像素内存（color / width / height）
  ↑
Canvas  ── Buffer 的绘制代理，所有画图方法都在这里
  ↑
Window  ── 只负责把 Canvas 的内容贴到屏幕上
```

三者的关系是**单向**的：`Canvas` 不知道 `Window` 存在。窗口不会自动刷新，**必须自己调 `render`**。

## 4. 最小可运行骨架

```cpp
#include <pa2d.h>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);                 // 画布，默认白色背景
    canvas.circle(320, 240, 80, Red_fill);   // 圆心 (320,240)，半径 80，红色填充

    Window window(640, 480, "Hello PA2D");   // 创建时是隐藏的
    window.show()                            // 显示
          .render(canvas)                    // 把画布贴上去
          .waitForClose();                   // 阻塞到用户关窗
    return 0;
}
```

要点：
- `Window` 构造后**不可见**，必须先 `show()`。
- `render()` 之后画面才会更新；此后修改 `canvas` 不会自动反映到窗口上。
- `waitForClose()` 会阻塞当前线程，**只适合静态画面**；要动画就不要用它。

## 5. 坐标语义（已实测，容易写错）

| 调用 | 语义 |
|---|---|
| `canvas.rect(x, y, w, h, style)` | `(x, y)` 是**左上角** |
| `canvas.circle(cx, cy, r, style)` | `(cx, cy)` 是**圆心** |
| `canvas.ellipse(cx, cy, w, h, style)` | 中心 + **完整宽高**（不是半径） |
| `canvas.sector(cx, cy, r, startDeg, endDeg, style)` | 角度为**度**，屏幕坐标系：0° 朝右、90° 朝下（**顺时针**） |
| `canvas.triangle(x0,y0, x1,y1, x2,y2, style)` | 三个顶点 |
| `canvas.line(x0, y0, x1, y1, style)` | 两端点 |
| `canvas.text(x, y, "文本", size, color, ...)` | `(x, y)` 是**行框左上角**（不是基线） |
| `canvas.textCentered(cx, cy, "文本", ...)` | 以 `(cx, cy)` 为**中心** |

Y 轴向下为正，与常见 GUI 一致。

## 6. 样式（Style）

用自定义字面量组合，字段含义：

| 字面量 | 含义 |
|---|---|
| `0xAARRGGBB_fill` | 填充色（ARGB） |
| `0xAARRGGBB_stroke` | 描边色 |
| `3_w` | 线宽 3 像素 |
| `25_r` | 圆角半径 25 |
| `arc` / `no_arc` | 扇形是否绘制圆弧 |
| `edges` / `no_edges` | 扇形是否绘制两条半径边 |

```cpp
Style style = 0x80FF0000_fill + 0xFF000000_stroke + 3_w + 12_r;
canvas.rect(100, 100, 200, 120, style);
```

**注意 `+` 的语义**：它不是「覆盖」，而是「只合并非默认值的字段」。因此：

- ✅ `base + no_edges`（关掉边）有效
- ✅ `base + arc`（重新打开圆弧）有效
- ❌ `style + None_fill` **无法**把填充改回全透明
- ❌ `style + 1_w` **无法**把线宽改回 1

需要「重置」某个字段时，**直接用默认值重新构造一个 Style**，不要靠 `+`。

## 7. 五个致命陷阱

### 7.1 中文编码（AI 最容易出错的一条）

`pa2d` 的默认文字编码是 **ANSI（中文 Windows 上是 GBK）**。所以：

- 源文件是 **GBK** 编码 → 中文字面量直接可用；
- 源文件是 **UTF-8**（AI 生成的几乎都是）→ **必须先声明**，否则文字全是乱码：

```cpp
#include <pa2d.h>
using namespace pa2d;

int main() {
    setTextEncoding(TextEncoding::UTF8);   // ← UTF-8 源文件必须写这一行
    Canvas canvas(400, 200);
    canvas.textCentered(200, 100, "你好，世界", 32, Black);
    Window window(400, 200, "中文").show().render(canvas).waitForClose();
    return 0;
}
```

如果不确定源文件编码：**优先把源码保存为 UTF-8 并加这一行**，这是最稳的组合。

**关于 `/utf-8`**：`pa2d.h` 本身是 GBK 编码的。若你的工程开启了 `/utf-8`（AI 工具生成的工程很常见），
MSVC 会对这个头文件报出大量 `C4828` 警告（"字符在当前源字符集中无效"）。

- 这些警告**不影响编译和运行**，可以忽略；
- 也可以只对该头文件关闭：`#pragma warning(push)` + `#pragma warning(disable: 4828)` 包住 `#include <pa2d.h>`；
- 但**中文字面量所在的那个 .cpp 必须**与其编译选项一致：UTF-8 源文件 → `/utf-8` + `setTextEncoding(UTF8)`；GBK 源文件 → 不加 `/utf-8` + 默认 ANSI。两者不能混。

### 7.2 alpha = 0 等于「不绘制」

渲染层用 `alpha > 0` 判断是否绘制。所以颜色 `0x00FFFFFF`（全透明）**不会画出任何东西**，而不是「画出一片透明」。
需要「不可见」时，直接不调用那次绘制。

### 7.3 `Window` 拷贝 = 新建一个窗口

`Window` 的拷贝构造会**真的创建第二个窗口**。因此：

- ❌ 绝不要放进 `std::vector<Window>`、不要按值传参、不要按值返回
- ✅ 用 `Window*`、`std::unique_ptr<Window>`，或者干脆只留一个局部变量

### 7.4 公共头里没有 `getRow` / `isValid`

`pa2d.h` 是**完整且唯一**的 API（这是一份刻意精简的协议）。以下成员**不存在**，不要在代码里调用：

- `Buffer::getRow(y)` → 用 `&buffer.color[y * buffer.width]` 或 `buffer.at(x, y)`
- `Buffer::isValid()` / `Canvas::isValid()` → 用 `width() > 0 && height() > 0`
- `FontStyle::getStyleBits()` / `isBold()` 等

### 7.5 没有 `pollEvents()`，动画靠 `isOpen()` 轮询

库不提供事件循环函数。动画写法见下一节。

## 8. 常用配方

### 8.1 动画循环

```cpp
#include <pa2d.h>
#include <cmath>
#include <thread>
#include <chrono>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);
    Window window(640, 480, "动画");

    float t = 0.0f;
    while (window.isOpen()) {
        canvas.clear(White);
        canvas.circle(320 + std::sin(t) * 120, 240, 40, Red_fill + Black_stroke);
        canvas.textCentered(320, 40, "ESC 或关窗退出", 20, DarkGray);

        window.render(canvas);                       // 每帧显式渲染
        t += 0.05f;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));  // ≈60 FPS
    }
    return 0;
}
```

**不要**在循环里调用 `waitForClose()`，它会一直阻塞到窗口关闭，动画就永远不动。

### 8.2 键盘与鼠标

```cpp
#include <windows.h>   // VK_* 虚拟键码需要它

window.onKey([](const KeyEvent& e) {
    if (e.key == VK_ESCAPE && e.pressed) { /* ESC 按下 */ }
});
window.onMouse([](const MouseEvent& e) {
    // e.button: 0=左 1=右 2=中 -1=滚轮 -2=移动 -3=离开
    if (e.button == 0 && e.pressed) { /* 左键按下，坐标 e.x / e.y */ }
});
```

字段名是 **`key`**（不是 `keyCode`），键值用 Windows 虚拟键码 `VK_*`。

### 8.3 文字

```cpp
canvas.text(20, 20, "左上角对齐", 24, Black);
canvas.textCentered(320, 240, "居中", 32, Red);
canvas.textInRect(20, 300, 300, 100, "在矩形内自动换行", 20, Black);
canvas.text(20, 420, "加粗斜体", 24, Black, FontStyle::Bold | FontStyle::Italic);
```

字体默认 `Microsoft YaHei`；要换字体就传最后一个 `fontName` 参数。

### 8.4 图像

```cpp
Canvas logo("logo.png");                 // 从文件加载，失败时宽高为 0
if (logo.width() > 0) {
    canvas.blit(logo, 10, 10);           // 直接贴
    canvas.drawScaled(logo, 400, 300, 2.0f);          // 以中心放大 2 倍
    canvas.drawRotated(logo, 400, 300, 30.0f);        // 以中心旋转 30°
}
```

### 8.5 滤镜（位于 `extensions/filter`，非核心库）

```cpp
#include "filter.h"        // 需把 extensions/filter/include 加入包含路径

Buffer& buf = canvas.getBuffer();
filter::grayscale(buf);                       // 灰度
filter::gaussianBlur(buf, 2.5f);              // 高斯模糊，sigma = 2.5
filter::bloom(buf, 0.55f, 6, 1.2f);           // 阈值 / 半径 / 强度
filter::invert(buf, FilterRect{0, 0, 200, 200});   // 只处理左上 200x200 区域
```

或用描述符链式：

```cpp
Filter::Bloom(0.6f, 8, 1.0f).in(FilterRect{0, 0, 320, 240}).apply(canvas.getBuffer());
```

## 9. 代码风格

- 缩进用 **Tab**，与项目现有代码一致
- `using namespace pa2d;` 放在 `main` 外或 `main` 内均可，但同一文件保持一致
- 注释用中文，简洁说明「这一步在做什么」，不要逐行翻译代码
- 不要引入第三方依赖；只用标准库 + PA2D

## 10. 提交前自检

1. `#include <pa2d.h>` 是否在？（滤镜另需 `#include "filter.h"`）
2. 中文字面量所在文件是 UTF-8 吗？如果是，有没有 `setTextEncoding(TextEncoding::UTF8)`？
3. `Window` 是否先 `show()` 再 `render()`？
4. 用了 `waitForClose()` 的场景是不是静态画面？动画是否改成了 `while (window.isOpen())`？
5. 有没有调用 `getRow` / `isValid` / `keyCode` 这些**不存在**的接口？
6. 有没有把 `Window` 放进容器或按值传递？
7. 依赖 AVX2 的机器——如果要在不支持的机器上演示，需要提前说明。

如果以上都满足，代码基本可以一次通过。
