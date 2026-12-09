# 从零开始用 PA2D

> Windows 部分在 **Windows 11 + VS2022 + CMake 4.0** 上按本文逐条跑过（✅）。
> Linux / macOS 按 CMakeLists 的实际逻辑整理，本机没有对应环境（⚠️）。

---

## ⚠️ 先分清两种东西

本文里会出现两种代码块，**它们的去处完全不同**：

| 标记 | 意思 | 怎么用 |
| --- | --- | --- |
| 📄 **文件** | 这是**某个文件的内容** | 用记事本 / VS Code 存成对应文件名 |
| ⌨️ **终端** | 这是要**敲进 PowerShell 的命令** | 回车执行 |

把 📄 的内容贴进终端会得到这种报错：

```
cmake_minimum_required(VERSION 3.20)
VERSION : 无法将"VERSION"项识别为 cmdlet、函数、脚本文件或可运行程序的名称
```

那是 PowerShell 在说「我不认识这个词」—— 因为它根本不是命令，是 CMake 脚本语法。

---

## 一、最短路径：3 条命令 + 2 个文件 ✅

不用安装、不用配环境变量、不用装 Ninja。

### 1) ⌨️ 把仓库拉进你的工程目录

```powershell
cd C:\你的工程目录
git clone https://github.com/thss192/PA2D.git third_party/PA2D
```

### 2) 📄 新建文件 `CMakeLists.txt`

放在**你的工程目录**下（和 `third_party` 同级）：

```cmake
cmake_minimum_required(VERSION 3.20)
project(hello LANGUAGES CXX)

add_subdirectory(third_party/PA2D)      # ← 核心就这一行

add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d)
```

### 3) 📄 新建文件 `main.cpp`

同目录下：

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

### 4) ⌨️ 配置并构建

```powershell
cmake -S . -B build
cmake --build build --config Release
```

> **不要加 `-G Ninja`。** Windows 上 CMake 默认用 Visual Studio 生成器，
> 只要装了 VS 的「使用 C++ 的桌面开发」就能用。Ninja 需要单独安装，默认没有。
> 见到这个报错就是没装 Ninja：
> `CMake was unable to find a build program corresponding to "Ninja"`

### 5) ⌨️ 运行

```powershell
.\build\Release\hello.exe
```

> **注意路径。** Visual Studio 生成器是多配置的，可执行文件在 `build\Release\` 下，
> 不是 `build\` 下。直接敲 `build\hello.exe` 会得到
> `无法加载模块"build"` —— PowerShell 把它当成模块名了，要写 `.\build\Release\hello.exe`。

**跑通就是这样**：一个 640×480 的窗口，深色背景、中间一个绿圆、下面一行字。

---

## 二、安装到系统（想要 `find_package` 时）✅

适合「多个工程共用一份」「想用 pkg-config」。**不需要 `-G Ninja`。**

### 1) ⌨️ 构建库

```powershell
cmake -S . -B build -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF `
                     -DPA2D_BUILD_TOOLS=OFF -DPA2D_BUILD_EXTENSIONS=OFF
cmake --build build --config Release
```

四个 `OFF` 表示只要库本体；去掉就是全编（18 个示例 + 测试）。

### 2) ⌨️ 安装

```powershell
cmake --install build --prefix C:/pa2d --config Release
```

```
C:/pa2d/include/pa2d.h
C:/pa2d/lib/pa2d.lib
C:/pa2d/lib/cmake/pa2d/pa2dConfig.cmake
```

### 3) 📄 你的 `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.20)
project(hello LANGUAGES CXX)

find_package(pa2d REQUIRED)
add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d::pa2d)
```

### 4) ⌨️ 构建你的程序

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH=C:/pa2d
cmake --build build --config Release
.\build\Release\hello.exe
```

> ### ⚠️ 这条路的坑：配置必须一致
>
> 装进去的 `pa2d.lib` 是 **Release** 编的。如果你的程序按 **Debug** 编，会得到：
>
> ```
> pa2d.lib(version.cpp.obj) : error LNK2038:
>     检测到“RuntimeLibrary”的不匹配项: 值“MD_DynamicRelease”不匹配值“MDd_DynamicDebug”
> ```
>
> 所以这里 `--config Release` 不能省。
>
> **第一节那条路没有这个问题** —— 库和你的程序在同一次构建里，配置天然一致。
> 这也是推荐第一节的原因。

---

## 三、其它编译器与平台

### 想用 Ninja（可选）

Ninja 不是 Windows 自带的，需要先装：

```powershell
winget install Ninja-build.Ninja
# 或者下载 ninja-win.zip 解压后把 ninja.exe 所在目录加进 PATH
ninja --version      # 确认能输出版本号
```

装好之后才可以用（单配置，`CMAKE_BUILD_TYPE` 这时才有意义）：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\hello.exe    # 注意：Ninja 没有 Release 子目录
```

### Windows + MinGW ✅

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

`-G "MinGW Makefiles"` 需要 `mingw32-make` 在 PATH 里。装了 MSYS2 的话也可以用
`-G Ninja`（需先装 Ninja）。

**MSVC 与 MinGW 编出来的 `.lib` 互不兼容**，两条路各用各的安装目录。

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

之后的构建方式与 Windows 相同（`add_subdirectory` 或 `find_package` 都行）。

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

---

## 五、确认装对了

| 检查项 | 怎么看 |
| --- | --- |
| 配置没报错 | `Configuring done` + `Generating done` |
| 编译没报错 | 最后一行是 `Linking CXX executable hello.exe` |
| 产物在哪 | VS 生成器：`build\Release\hello.exe`；Ninja：`build\hello.exe` |
| 能跑 | 窗口出现、画面正确、关窗后程序正常退出 |
| 只编了库 | 构建目录里没有 `example_*` —— 子项目模式默认不编示例 |

---

## 六、常见错误对照

| 报错 | 真正的原因 | 处理 |
| --- | --- | --- |
| `无法将"XXX"项识别为 cmdlet` | **把 CMake 文件内容贴进终端了** | 它要写进 `CMakeLists.txt`，不是敲进 PowerShell |
| `unable to find a build program corresponding to "Ninja"` | 没装 Ninja | 去掉 `-G Ninja`，用默认 VS 生成器 |
| `CMAKE_CXX_COMPILER not set` | 生成器初始化失败连带导致；或 VS 没装 C++ 工作负载 | 先解决生成器问题；确认 VS 装了「使用 C++ 的桌面开发」 |
| `无法加载模块"build"` | 运行路径写错 | 写 `.\build\Release\hello.exe`（VS）或 `.\build\hello.exe`（Ninja） |
| `LNK2038 ... MD_DynamicRelease / MDd_DynamicDebug` | 库和程序配置不同 | 加 `--config Release`，或改用第一节的 `add_subdirectory` |
| `LNK2019 unresolved external symbol` | 没链接 `pa2d` | 检查 `target_link_libraries(... PRIVATE pa2d)` |
| `Could not find ... "pa2d"` | 装了但没告诉 CMake 在哪 | 加 `-DCMAKE_PREFIX_PATH=<安装目录>` |
| `ft2build.h: No such file` | 缺 FreeType 开发包 | 装 `libfreetype6-dev` |
| `png.h: No such file` | 缺 libpng | 装 `libpng-dev` |
| 中文乱码 | 源文件编码与库的解码方式不一致 | 见第三节 |
| 程序一闪就退出 | Linux/macOS 上 `Loop` 无窗口，或用了 Windows 专属 `Window` | 见 [LAYERS.md](LAYERS.md) |

---

## 七、下一步

- 最短的一份示例源码：[`examples/simple.cpp`](../examples/simple.cpp)
- 想看能做什么：`examples/` 下 18 个游戏，桌面与浏览器同源
- 想理解分层（画布 / 循环 / 窗口的边界与可移植性契约）：[`LAYERS.md`](LAYERS.md)
- 各平台能力差异：[`PLATFORMS.md`](PLATFORMS.md)