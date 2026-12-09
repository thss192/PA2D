# 从零开始用 PA2D

> 本文的 Windows 命令在 **Windows 11 + VS2022 + CMake 4.0 + MinGW-w64 (g++ 15)** 上逐条跑过，
> 标 ✅；Linux / macOS 部分按 CMakeLists 的实际逻辑整理，本机没有对应环境，标 ⚠️。

---

## 一、先选一条路

| 你想做什么 | 看哪一节 |
| --- | --- |
| Windows 上写桌面程序（MSVC） | **A** |
| Windows 上用 GCC / MinGW | **B** |
| Linux / macOS | **C** |
| 只想先看看效果，不想装任何东西 | **D** |

---

## 二、获取源码

目前**没有发布安装包**，唯一的分发渠道是源码仓库：

```bash
git clone https://github.com/thss192/PA2D.git
cd PA2D
```

> 官网下载区的按钮指向 GitHub，也是这个原因。
> 想用 Release 形式的二进制，需要到 [Releases](https://github.com/thss192/PA2D/releases)
> 看有没有对应版本；没有就只能从源码构建。

---

## A. Windows + MSVC ✅

### 1) 准备

- Visual Studio 2022，安装时勾选「使用 C++ 的桌面开发」
- CMake 3.16 以上
- 全部命令都在 **VS 开发者命令行**里执行（开始菜单搜 "x64 Native Tools Command Prompt"）

### 2) 构建库（只要库，约 1 分钟）

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF ^
      -DPA2D_BUILD_TOOLS=OFF -DPA2D_BUILD_EXTENSIONS=OFF
cmake --build build
```

四个 `OFF` 是在告诉 CMake「我只要库本体」，能省掉编译示例和测试的时间。
想看示例就把它们去掉（默认全开）。

产出：`build\lib\pa2d.lib`

### 3) 安装到一个固定位置

```bat
cmake --install build --prefix C:/pa2d
```

装完长这样：

```
C:/pa2d/include/pa2d.h
C:/pa2d/lib/pa2d.lib
C:/pa2d/lib/cmake/pa2d/pa2dConfig.cmake
```

### 4) 新建你的工程

建个空目录，放两个文件：

**`CMakeLists.txt`**

```cmake
cmake_minimum_required(VERSION 3.16)
project(hello_pa2d LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)

find_package(pa2d REQUIRED)                    # ① 找库
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d::pa2d) # ② 链接
```

**`main.cpp`**

```cpp
#include <pa2d.h>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);
    Loop loop(640, 480, "Hello PA2D");      // 桌面 = 窗口，Web = 页面画布

    while (loop.next()) {
        canvas.clear(0xFF1E1E2E);
        canvas.circle(320, 240, 80, 0xFFA6E3A1_fill);
        canvas.textCentered(320, 360, "Hello PA2D", 28, 0xFFCDD6F4, FontStyle::Bold);
        loop.present(canvas);
    }
    return 0;
}
```

### 5) 构建你的程序

```bat
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/pa2d
cmake --build build --config Release
```

> ### ⚠️ 这一步最常见的坑：`--config Release` 不能省
>
> 不指定生成器时，Windows 上 CMake 默认用 Visual Studio 生成器，它是一个**多配置**
> 生成器，默认配置是 **Debug**。而第 3 步装进去的 `pa2d.lib` 是 **Release** 编的。
> 两者混用会得到一堆这样的链接错误：
>
> ```
> pa2d.lib(version.cpp.obj) : error LNK2038:
>     检测到“RuntimeLibrary”的不匹配项: 值“MD_DynamicRelease”不匹配值“MDd_DynamicDebug”
> ```
>
> 解决办法选一个即可：
> - 构建时加 `--config Release`（推荐）
> - 或者配置时也指定单配置生成器：`-G Ninja -DCMAKE_BUILD_TYPE=Release`
>
> 想用 Debug 调试自己的程序，就得让库也有 Debug 版本 —— PA2D 的安装脚本目前只装
> 一种配置，所以请保持「库和程序同配置」。

### 6) 运行

```bat
build\Release\hello.exe
```

应该弹出一个 640×480 的窗口，深色背景、中间一个绿色圆、下面一行字。

---

## B. Windows + MinGW ✅

差异只有「用哪个编译器」，其它步骤与 A 相同。

```bat
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release ^
      -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF ^
      -DPA2D_BUILD_TOOLS=OFF -DPA2D_BUILD_EXTENSIONS=OFF
cmake --build build
cmake --install build --prefix C:/pa2d-mingw
```

你的程序侧：

```bat
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/pa2d-mingw
cmake --build build
```

**注意：MSVC 和 MinGW 编出来的 `.lib` 互不兼容**，两条路要用各自的安装目录。

中文显示：MinGW 下如果中文变乱码，是你的源文件编码与运行库字符集不一致。
PA2D 在 Windows 上默认按 ANSI（中文环境即 GBK）解码字符串，所以源文件要么存成
GBK，要么在程序里显式切到 UTF-8：

```cpp
pa2d::setTextEncoding(pa2d::TextEncoding::UTF8);
```

---

## C. Linux / macOS ⚠️

这两个平台的差异在于**依赖**：文字用 FreeType，字体匹配用 fontconfig，图片用 libpng。

### Debian / Ubuntu

```bash
sudo apt install build-essential cmake pkg-config \
                 libfreetype6-dev libfontconfig1-dev libpng-dev
```

### Fedora / RHEL

```bash
sudo dnf install gcc-c++ cmake pkgconfig freetype-devel fontconfig-devel libpng-devel
```

### macOS（Homebrew）

```bash
brew install cmake pkg-config freetype fontconfig libpng
```

Homebrew 的 freetype 和 fontconfig 是 keg-only，cmake 找不到时把它们的 pkgconfig
目录加进环境变量：

```bash
export PKG_CONFIG_PATH="$(brew --prefix freetype)/lib/pkgconfig:$(brew --prefix fontconfig)/lib/pkgconfig"
```

### 构建与安装（三者相同）

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build --prefix /usr/local
```

> Linux 上 `Loop` 是**无窗口**的：能离屏渲染、能出图，但没有窗口和输入。
> `Window`（多窗口、菜单、剪贴板）只在 Windows 提供。详见 [LAYERS.md](LAYERS.md)。

### 非 CMake 工程

安装时还会生成 `pa2d.pc`，可以直接用 pkg-config：

```bash
g++ main.cpp $(pkg-config --cflags --libs pa2d)
```

---

## D. 浏览器（不用安装任何东西）✅

三种玩法，从轻到重：

| 想做的事 | 地址 |
| --- | --- |
| 玩示例游戏，看效果 | <https://prismarch.cn/new/> |
| 在线写 C++ 并编译运行 | <https://prismarch.cn/new/playground/> |
| 自己把库编译成 wasm | 见下 |

自己构建 wasm（需要 [Emscripten](https://emscripten.org/) 和 [SIMDe](https://github.com/simd-everywhere/simde)）：

```powershell
# 在仓库根目录
powershell -File dev\wasm\build.ps1 -Test snake -Out out\snake.js
```

`-Test` 可以是 `dev/wasm/test/` 下的名字，也可以是 `examples/` 下的游戏名
（比如 `snake`、`tetris`、`2048`）。

> Web 端的画布内存格式与桌面端不同（RGBA vs BGRA），这是为了让像素能直接交给浏览器，
> 细节见 `pa2d.h` 里 `Color` 的注释。对使用者是透明的。

---

## 三、确认你装对了

| 检查项 | 怎么看 |
| --- | --- |
| 头文件在 | `C:/pa2d/include/pa2d.h` 存在 |
| 库在 | `C:/pa2d/lib/pa2d.lib` 存在 |
| CMake 能找到 | `find_package(pa2d REQUIRED)` 不报错 |
| 链接成功 | 能生成 `.exe` |
| 能跑 | 窗口出现、画面正确、关掉窗口程序正常退出 |

`find_package` 报错时，先确认 `CMAKE_PREFIX_PATH` 指向的是**安装目录**（含
`lib/cmake/pa2d/` 的那一级），不是源码目录。

---

## 四、常见错误对照

| 报错 | 原因 | 处理 |
| --- | --- | --- |
| `LNK2038 ... RuntimeLibrary ... MD_DynamicRelease / MDd_DynamicDebug` | 库和程序配置不同（Release vs Debug） | 加 `--config Release`，或统一用 `-G Ninja -DCMAKE_BUILD_TYPE=Release` |
| `LNK2019 unresolved external symbol` | 没链接 `pa2d::pa2d` | 检查 `target_link_libraries` |
| `无法打开文件 pa2d.lib` | 找不到安装位置 | 加 `-DCMAKE_PREFIX_PATH=<安装目录>` |
| `Could not find a package configuration file provided by "pa2d"` | 同上，或装的不是 CMake 包 | 重装；确认 `lib/cmake/pa2d/pa2dConfig.cmake` 存在 |
| Linux 上 `ft2build.h: No such file` | 缺 FreeType 开发包 | 装 `libfreetype6-dev` |
| Linux 上 `找不到 png.h` | 缺 libpng | 装 `libpng-dev` |
| 中文显示成乱码 | 源文件编码与库的解码方式不一致 | 见 B 节末尾 |
| 程序一启动就退出、没窗口 | 在 Linux/macOS 上 `Loop` 无窗口；或用了 `Window`（Windows 专属） | 见 [LAYERS.md](LAYERS.md) |

---

## 五、下一步

- 想读源码：[`examples/simple.cpp`](../examples/simple.cpp) 是最短的一份
- 想看能做什么：`examples/` 下有 18 个游戏，桌面和浏览器同源
- 想理解分层（画布 / 循环 / 窗口的边界与可移植性契约）：[`LAYERS.md`](LAYERS.md)
- 各平台能力差异：[`PLATFORMS.md`](PLATFORMS.md)