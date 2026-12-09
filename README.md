<a id="chinese"></a>
# PA2D 图形库
[English](#english) | [中文](#chinese)

您可以通过访问官网 <https://PrismArch.cn> 了解更多信息

PA2D 是一个基于CPU管道的、高性能且轻量、过程透明的图形库，如同它的名字一样：  
1. **PrismArch** - 注重接口与整体架构的设计理念  
2. **Pixel Accelerated** - CPU端对像素位图进行操作  
3. **Procedural Algorithm** - 全过程透明，搭建整个渲染管线  

它的不同之处：  
1. **技术独特** ：基于位图的软渲染管道，CPU端图形绘制(SIMD优化)
2. **学习友好** ：不沿用旧范式，有着像素渲染的纯粹性、接口极简的易用性
3. **画布为中心** ：画布是唯一的真相，窗口只是视图——一块画布可以被多个窗口同时显示，
   每个窗口取它的不同区域；窗口各自一线程，互不干扰。渲染逻辑与窗口逻辑彻底解耦
4. **接口易用** ：坚持统一的C++风格接口，智能提示友好，极少使用枚举和状态机
5. **功能精简** ：默认透明度、抗锯齿，支持各种图像操作与混合模式等常用功能
6. **简洁头文件** ：整合制作了外部头文件，impl隐藏内部实现，易于查阅API，注释对AI友好
7. **性能充足** ：可用于2D游戏与自绘界面（控件层需自行搭建），位图预处理与SIMD可使效率优化十几倍

以下是简单的示例代码
```cpp
#include<pa2d.h>
using namespace pa2d;

int main(){
  // 一个画布
  Canvas canvas(640, 480);
  // 主循环：桌面端是真实窗口，Web / Linux / macOS 是各自的后端
  Loop loop(640, 480, "My window");

  while (loop.next()) {
    canvas.clear(White);
    // 构造样式：半透明红色填充 + 半透明蓝色线框 + 3像素线宽 + 25像素圆角
    Style style = 0x80FF0000_fill + 0x800000FF_stroke + 3_w + 25_r;
    canvas.rect(100, 100, 200, 100, style);
    loop.present(canvas);
  }
  return 0;
}
```
  
## 示例

`examples/` 下有 **18 个可直接运行的小游戏**，外加若干工具示例。每个都刻意只讲一个技术点，
并共用同一套配色（`examples/palette.h`），可以按需挑一个对照读：

| 类别 | 示例与它讲的东西 |
| --- | --- |
| **网格** | `snake` 固定步长推进 · `2048` 二维滑动化简成一维 · `tetris` 用 4×4 方阵表示方块（旋转即转置） · `minesweeper` 鼠标边沿检测、显式栈展开 · `puzzle15` 洗牌必须用随机合法移动才可解 |
| **物理** | `flappy` dt 积分与滚动 · `landing` 二维受力与软着陆三条件 · `jump` AABB 碰撞（只在从上方落下时落地） |
| **弹球类** | `pong` 速度归一化（只改快慢不改角度） · `breakout` 反弹角度由击打位置决定 |
| **对象管理** | `space` 用 vector 管理生灭对象 · `tower` 沿路点行进与射程索敌 |
| **棋牌** | `gomoku` 四方向连子判定与评分式 AI · `tictactoe` 连线判定枚举与启发式 |
| **益智** | `sudoku` 回溯求解并逐步演示 · `maze` DFS 生成与 BFS 最短路 · `memory` 用状态机管翻牌 · `life` 双缓冲与细胞自动机 |

```bash
cmake --build build --target example_snake
./build/bin/example_snake
```

不想本地编译的话，同样的 18 个游戏可以直接在官网 <https://prismarch.cn/new/> 上玩。

## 平台支持

用 `Loop` + `Canvas` 写的代码，四个平台都能跑；`Window`（菜单、光标、多窗口等）只在 Windows 提供。

| 平台 | 主循环 | 文字 | 图片 | 窗口 / 菜单 |
| --- | --- | --- | --- | --- |
| **Windows** | `Loop` + 真实窗口 | GDI+ | WIC（PNG / JPEG / GIF / BMP / TIFF） | ✅ 完整 |
| **Linux** | `Loop`（无窗口，离屏） | FreeType | PNG | ❌ |
| **macOS** | `Loop` + 真实窗口（Cocoa） | FreeType | PNG | ❌（`Window` 未实现） |
| **WebAssembly** | `Loop`（页面画布） | Canvas2D | 浏览器解码（需预登记资产） | ❌ |

各平台的差异、已知限制与构建方式，见 [docs/PLATFORMS.md](docs/PLATFORMS.md)。
分层的职责边界、可移植性契约与多窗口线程模型，见 [docs/LAYERS.md](docs/LAYERS.md)。

本项目采用MIT许可

## 安装与配置

PA2D主要在 **Microsoft Visual Studio (MSVC)** 上开发和测试。核心库同样可用 GCC / Clang（如 MinGW-w64）编译，详见下方说明。

**Visual Studio用户 - 零配置体验**：
1. 从[官网](https://PrismArch.cn)下载安装程序
2. 运行安装程序，自动配置开发环境
3. 新建项目后直接使用 `#include <pa2d.h>` 即可

**从源码构建（CMake）**：

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix <安装目录>
```

安装后可直接在自己的 CMake 工程中引用：

```cmake
find_package(pa2d 1.0 REQUIRED)
target_link_libraries(your_target PRIVATE pa2d::pa2d)
```

**其他编译器用户**：
GCC / Clang（如 MinGW-w64）现已可直接编译核心库，CMake 会自动补上 `-mavx2 -mfma` 以及所需系统库（`gdiplus`、`ole32`、`windowscodecs`、`shell32` 等）。若手动调用编译器，需要自行添加这两个编译选项并链接上述库。

**在浏览器里直接运行**：
绘图核心已通过 Emscripten + SIMDe 编译为 WebAssembly。官网 <https://prismarch.cn/new/> 上可以直接玩到上面那 18 个游戏（同一份源码编译而来），也可以在 [Playground](https://prismarch.cn/new/playground/) 里在线写代码、编译、运行。移植层源码在 [`web/`](./web)，平台能力差异（窗口、文件、菜单等在 Web 端的行为）见 [`web/PORTING.md`](./web/PORTING.md)。

## 贡献者

感谢以下贡献者的代码与想法：

- [@silunuo](https://github.com/silunuo)：图像滤镜系统（`extensions/filter`，19 种滤镜），以及跨编译器兼容层的雏形


<a id="english"></a>
# PA2D Graphics Library
[English](#english) | [中文](#chinese)

You can visit the official website <https://PrismArch.cn> for more information.

PA2D is a CPU pipeline-based, high-performance, lightweight, and process-transparent graphics library. As its name suggests:
1. **PrismArch** - Focus on interface and overall architecture design philosophy
2. **Pixel Accelerated** - CPU-side operations on pixel bitmaps
3. **Procedural Algorithm** - Fully transparent process, building the entire rendering pipeline

Its distinctive features:
1. **Unique Technology**: Bitmap-based software rendering pipeline, CPU-side graphics drawing with SIMD optimization
2. **Learning-Friendly**: Breaks away from old paradigms, offering the purity of pixel rendering with minimalist and intuitive interfaces
3. **Canvas-Centric**: The canvas is the single source of truth; windows are only views of it. One canvas can be displayed by several windows at once, each showing a different region, each on its own thread without interfering. Rendering is fully decoupled from windowing
4. **User-Friendly Interface**: Maintains consistent C++-style interfaces, IDE-friendly with intelligent suggestions, rarely uses enumerations or state machines
5. **Streamlined Features**: Built-in transparency and anti-aliasing, supports various image operations and blend modes among other essential functions
6. **Concise Header File**: Consolidated external header files, hides internal implementation with impl, easy to browse APIs, with AI-friendly comments
7. **Adequate Performance**: Suitable for 2D games and self-drawn interfaces (a widget layer is yours to build), bitmap preprocessing and SIMD can boost efficiency by over tenfold

Here's a simple example code:

```cpp
#include<pa2d.h>
using namespace pa2d;

int main(){
    // Create a canvas
    Canvas canvas(640, 480);
    // Main loop: a real window on desktop, a platform backend on Web / Linux / macOS
    Loop loop(640, 480, "My window");

    while (loop.next()) {
        canvas.clear(White);
        // Semi-transparent red fill + semi-transparent blue stroke + 3px width + 25px radius
        Style style = 0x80FF0000_fill + 0x800000FF_stroke + 3_w + 25_r;
        canvas.rect(100, 100, 200, 100, style);
        loop.present(canvas);
    }
    return 0;
}
```

## Examples

`examples/` ships **18 runnable mini-games** plus a few tool demos. Each one deliberately
teaches a single technique and they all share one palette (`examples/palette.h`):

| Category | Examples and what they teach |
| --- | --- |
| **Grid** | `snake` fixed-step ticking · `2048` reducing a 2D slide to a 1D compress+merge · `tetris` modelling pieces as 4×4 matrices (rotate = transpose) · `minesweeper` mouse edge detection, iterative flood fill · `puzzle15` shuffle must use random *legal* moves to stay solvable |
| **Physics** | `flappy` dt integration and scrolling · `landing` 2D thrust and the three soft-landing conditions · `jump` AABB collision (land only when falling onto a top edge) |
| **Ball** | `pong` velocity normalisation (change speed, not angle) · `breakout` bounce angle derived from the hit position |
| **Object management** | `space` managing spawn/destroy with a vector · `tower` waypoint walking and nearest-target acquisition |
| **Board games** | `gomoku` four-direction run detection and a scoring AI · `tictactoe` line-table win check and a simple heuristic |
| **Puzzle** | `sudoku` backtracking solver with step-by-step playback · `maze` DFS generation and BFS shortest path · `memory` a state machine for card flipping · `life` double buffering and cellular automata |

```bash
cmake --build build --target example_snake
./build/bin/example_snake
```

All 18 also run in the browser at <https://prismarch.cn/new/> — no local toolchain needed.

## Platform Support

Code written against `Loop` + `Canvas` runs on all four platforms. `Window` (menus, cursors, multi-window) is Windows-only.

| Platform | Main loop | Text | Images | Window / menus |
| --- | --- | --- | --- | --- |
| **Windows** | `Loop` + real window | GDI+ | WIC (PNG / JPEG / GIF / BMP / TIFF) | ✅ full |
| **Linux** | `Loop` (headless) | FreeType | PNG | ❌ |
| **macOS** | `Loop` + real window (Cocoa) | FreeType | PNG | ❌ (`Window` not implemented) |
| **WebAssembly** | `Loop` (page canvas) | Canvas2D | Browser-decoded (pre-registered assets) | ❌ |

See [docs/PLATFORMS.md](docs/PLATFORMS.md) for per-platform differences, known limits and build instructions.
See [docs/LAYERS.md](docs/LAYERS.md) for the layer boundaries, the portability contract and the multi-window threading model.

This project is licensed under MIT.

## Installation & Configuration

PA2D is primarily developed and tested on **Microsoft Visual Studio (MSVC)**. The core library also builds with GCC / Clang (e.g. MinGW-w64) — see below.

**Visual Studio Users - Zero‑Configuration Experience**:
1. Download the installer from the [official website](https://PrismArch.cn)
2. Run the installer to automatically set up the development environment
3. Simply use `#include <pa2d.h>` in your new project

**Building from source (CMake)**:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix <prefix>
```

Then in your own CMake project:

```cmake
find_package(pa2d 1.0 REQUIRED)
target_link_libraries(your_target PRIVATE pa2d::pa2d)
```

**Other Compiler Users**:
GCC / Clang (e.g. MinGW-w64) can now build the core library directly; CMake adds `-mavx2 -mfma` and the required system libraries (`gdiplus`, `ole32`, `windowscodecs`, `shell32`, ...) automatically. If you invoke the compiler manually, add those options and link those libraries yourself.

**Run it in the browser**:
The rendering core is compiled to WebAssembly via Emscripten + SIMDe. The same 18 games listed above are playable at <https://prismarch.cn/new/>, and you can write, compile and run code online in the [Playground](https://prismarch.cn/new/playground/). Porting sources live in [`web/`](./web); platform differences (window, files, menus) are documented in [`web/PORTING.md`](./web/PORTING.md).

## Contributors

Thanks to the following people for their code and ideas:

- [@silunuo](https://github.com/silunuo): image filter system (`extensions/filter`, 19 filters) and the initial cross-compiler compatibility layer
