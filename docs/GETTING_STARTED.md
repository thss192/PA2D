# 从零开始用 PA2D

> Windows 部分在 **Windows 11 + VS2022 + CMake 4.0 + MinGW-w64 (g++ 15)** 上逐条跑过（✅）；
> Linux / macOS 按 CMakeLists 的实际逻辑整理，本机没有对应环境（⚠️）。

---

## 一、最短路径：4 条命令，不用安装 ✅

适合「我就想试试」「我在做自己的项目，顺手用一下」。

### 1) 把仓库放进你的工程

```bash
cd 你的工程目录
git clone https://github.com/thss192/PA2D.git third_party/PA2D
```

### 2) 你的 `CMakeLists.txt` 只有这一行需要关心

```cmake
cmake_minimum_required(VERSION 3.20)
project(hello LANGUAGES CXX)

add_subdirectory(third_party/PA2D)      # ← 就这一行

add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d)
```

### 3) `main.cpp`

```cpp
#include <pa2d.h>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);
    Loop loop(640, 480, "Hello PA2D");     // 桌面 = 窗口，Web = 页面画布

    while (loop.next()) {
        canvas.clear(0xFF1E1E2E);
        canvas.circle(320, 240, 80, 0xFFA6E3A1_fill);
        canvas.textCentered(320, 360, "Hello PA2D", 28, 0xFFCDD6F4, FontStyle::Bold);
        loop.present(canvas);
    }
    return 0;
}
```

### 4) 构建

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\hello.exe
```

**就这样。** 没有安装步骤、没有 `CMAKE_PREFIX_PATH`、也不会顺带编 18 个示例
—— PA2D 作为子项目时默认只编库自己。

> 想让它自动下载而不是手动 clone，把第 2 步换成 FetchContent：
>
> ```cmake
> include(FetchContent)
> FetchContent_Declare(pa2d
>     GIT_REPOSITORY https://github.com/thss192/PA2D.git
>     GIT_TAG        main)
> FetchContent_MakeAvailable(pa2d)
> target_link_libraries(hello PRIVATE pa2d)
> ```

---

## 二、安装到系统（想要 `find_package` 时）✅

适合「我要在多个工程里共用一份」「我想用 pkg-config」。

### 1) 构建库

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF ^
      -DPA2D_BUILD_TOOLS=OFF -DPA2D_BUILD_EXTENSIONS=OFF
cmake --build build
```

四个 `OFF` 表示只要库本体，能省掉编译示例与测试的时间（去掉就是全编）。

### 2) 安装

```bat
cmake --install build --prefix C:/pa2d
```

```
C:/pa2d/include/pa2d.h
C:/pa2d/lib/pa2d.lib
C:/pa2d/lib/cmake/pa2d/pa2dConfig.cmake
```

### 3) 你的工程

```cmake
find_package(pa2d REQUIRED)
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d::pa2d)
```

```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/pa2d
cmake --build build
```

> ### ⚠️ 这条路最常见的坑
>
> 不指定 `-G` 时，Windows 上 CMake 默认用 Visual Studio 生成器 —— 它是**多配置**
> 生成器，默认配置是 **Debug**；而装进去的 `pa2d.lib` 是 **Release** 编的。混用会报：
>
> ```
> pa2d.lib(version.cpp.obj) : error LNK2038:
>     检测到“RuntimeLibrary”的不匹配项: 值“MD_DynamicRelease”不匹配值“MDd_DynamicDebug”
> ```
>
> 解法：给构建命令加 `--config Release`，或干脆用上面的 `-G Ninja -DCMAKE_BUILD_TYPE=Release`。
>
> **这也是第一节那条路更省事的原因** —— 库和你的程序在同一次构建里，配置天然一致。

---

## 三、其它编译器与平台

### Windows + MinGW ✅

把编译器换掉即可，其余步骤不变：

```bat
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix C:/pa2d-mingw
```

**MSVC 与 MinGW 的 `.lib` 互不兼容**，两条路各用各的安装目录。

中文乱码时：Windows 上库默认按 ANSI（中文即 GBK）解码字符串。源文件存成 GBK，
或在程序里显式切换：

```cpp
pa2d::setTextEncoding(pa2d::TextEncoding::UTF8);
```

### Linux / macOS ⚠️

差异在依赖：文字用 FreeType，字体匹配用 fontconfig，图片用 libpng。

**Debian / Ubuntu**

```bash
sudo apt install build-essential cmake pkg-config \
                 libfreetype6-dev libfontconfig1-dev libpng-dev
```

**Fedora / RHEL**

```bash
sudo dnf install gcc-c++ cmake pkgconfig freetype-devel fontconfig-devel libpng-devel
```

**macOS（Homebrew）**

```bash
brew install cmake pkg-config freetype fontconfig libpng
export PKG_CONFIG_PATH="$(brew --prefix freetype)/lib/pkgconfig:$(brew --prefix fontconfig)/lib/pkgconfig"
```

之后的构建方式与 Windows 相同。也可以在 `CMakeLists.txt` 里直接
`add_subdirectory(third_party/PA2D)`，不必安装。

> Linux 上 `Loop` 是**无窗口**的：能离屏渲染，但没有窗口和输入。
> `Window`（多窗口、菜单、剪贴板）只在 Windows 提供，详见 [LAYERS.md](LAYERS.md)。

### 非 CMake 工程（Linux/macOS）

安装时会生成 `pa2d.pc`：

```bash
g++ main.cpp $(pkg-config --cflags --libs pa2d)
```

---

## 四、浏览器（不用装任何东西）✅

| 想做的事 | 地址 |
| --- | --- |
| 玩示例游戏 | <https://prismarch.cn/new/> |
| 在线写 C++ 编译运行 | <https://prismarch.cn/new/playground/> |
| 自己构建 wasm | 见下 |

```powershell
# 需要 Emscripten 与 SIMDe
powershell -File dev\wasm\build.ps1 -Test snake -Out out\snake.js
```

`-Test` 可以是 `dev/wasm/test/` 下的名字，也可以是 `examples/` 下的游戏名
（`snake`、`tetris`、`2048` …）。

> Web 端画布内存格式与桌面不同（RGBA vs BGRA），为的是让像素能直接交给浏览器。
> 对使用者透明，细节见 `pa2d.h` 里 `Color` 的注释。

---

## 五、确认装对了

| 检查项 | 怎么看 |
| --- | --- |
| CMake 找到库 | 配置阶段没有 `find_package` / `add_subdirectory` 报错 |
| 链接成功 | 生成了 `.exe`（或 Linux 上的可执行文件） |
| 能跑 | 窗口出现、画面正确、关窗后程序正常退出 |
| 只编了库 | 第一节那条路里，构建产物只有你的 `hello`，没有 `example_*` |

---

## 六、常见错误对照

| 报错 | 原因 | 处理 |
| --- | --- | --- |
| `LNK2038 ... MD_DynamicRelease / MDd_DynamicDebug` | 库和程序配置不同 | 加 `--config Release`，或统一 `-G Ninja -DCMAKE_BUILD_TYPE=Release` |
| `LNK2019 unresolved external symbol` | 没链接 `pa2d` | 检查 `target_link_libraries(... PRIVATE pa2d)` |
| `无法打开文件 pa2d.lib` | 找不到安装位置 | 加 `-DCMAKE_PREFIX_PATH=<安装目录>` |
| `Could not find ... "pa2d"` | 同上，或装的不是 CMake 包 | 确认 `lib/cmake/pa2d/pa2dConfig.cmake` 存在 |
| `ft2build.h: No such file` | 缺 FreeType 开发包 | 装 `libfreetype6-dev` |
| `png.h: No such file` | 缺 libpng | 装 `libpng-dev` |
| 中文乱码 | 源文件编码与库的解码方式不一致 | 见第三节末尾 |
| 程序一闪就退出 | Linux/macOS 上 `Loop` 无窗口，或用了 Windows 专属的 `Window` | 见 [LAYERS.md](LAYERS.md) |

---

## 七、下一步

- 最短的一份示例源码：[`examples/simple.cpp`](../examples/simple.cpp)
- 想看能做什么：`examples/` 下 18 个游戏，桌面与浏览器同源
- 想理解分层（画布 / 循环 / 窗口的边界与可移植性契约）：[`LAYERS.md`](LAYERS.md)
- 各平台能力差异：[`PLATFORMS.md`](PLATFORMS.md)