# 三分钟跑起来

## 1. 找一个空文件夹，粘贴这 5 行

```powershell
git clone https://github.com/thss192/PA2D.git third_party/PA2D
Copy-Item third_party/PA2D/examples/quickstart/* .
cmake -S . -B build
cmake --build build --config Release
.\build\Release\hello.exe
```

**看到窗口就是成功**：640×480，深色背景，中间一个绿圆，下面一行字。

前提只有一个：装了 Visual Studio 2022，且勾选了「使用 C++ 的桌面开发」。
不需要装 Ninja，不需要配环境变量，也不用改动任何文件 —— 模板会自己拷过来。

> 提示：`git clone` 那一行要联网；仓库约 86 MB，第一次会慢一点。

---

## 2. 然后改 `main.cpp`

它就在当前目录。改完重新跑：

```powershell
cmake --build build --config Release
.\build\Release\hello.exe
```

（不用重新 `cmake -S . -B build`，只有改 `CMakeLists.txt` 时才需要。）

---

## 3. 把这套用进你自己的工程

你的 `CMakeLists.txt` 里加两行就够了：

```cmake
add_subdirectory(第三方/PA2D)
target_link_libraries(你的程序 PRIVATE pa2d)
```

`add_subdirectory` 里的路径指向 PA2D 仓库所在位置。

---

## 出错了看这里

| 现象 | 原因 | 怎么办 |
| --- | --- | --- |
| `无法将"VERSION"项识别为 cmdlet` | 把 `CMakeLists.txt` 的内容贴进终端了 | 那是文件内容，不是命令；模板已经帮你写好，别手动敲 |
| `unable to find a build program corresponding to "Ninja"` | 用了 `-G Ninja` 但没装 Ninja | 去掉 `-G Ninja`，用默认的 VS 生成器 |
| `无法加载模块"build"` | 运行路径不对 | 写全：`.\build\Release\hello.exe` |
| `LNK2019 unresolved external symbol` | 没链接 pa2d | 检查 `target_link_libraries(... PRIVATE pa2d)` |
| 配置卡住十几秒没输出 | 在检测编译器 | 正常，等它 |
| 窗口一闪就没了 | 程序跑完了或者崩了 | 在 `main()` 结尾加 `std::cin.get();` 看住窗口 |

还有别的报错，把**完整输出**贴出来。

---

## 其它平台

### Linux / Ubuntu

```bash
sudo apt install build-essential cmake pkg-config \
                 libfreetype6-dev libfontconfig1-dev libpng-dev
```

macOS 用 Homebrew 装 `cmake pkg-config freetype fontconfig libpng`。
装完依赖后，同样用上面那 5 行（`Copy-Item` 换成 `cp`，路径换成 `./build/hello`）。
Linux 上 `Loop` 没有窗口，只有离屏渲染。

### 不想装任何东西

<https://prismarch.cn/new/> 直接玩示例，<https://prismarch.cn/new/playground/> 在线写代码。

### 本地跑网页版

```powershell
git clone https://github.com/thss192/PA2D.git
cd PA2D
powershell -File dev\website\serve.ps1
```

然后打开 <http://127.0.0.1:8099/>。18 个游戏和官网上是同一份代码。

首次运行需要预编译的 wasm（新克隆的仓库里没有），脚本会提示你先构建：

```powershell
powershell -File dev\website\serve.ps1 -Build
```

构建要 10 分钟左右，需要 Emscripten 和 Node.js。

**本地也能写代码编译运行**：Playground（<http://127.0.0.1:8099/playground/>）里的
「运行」会调用本地服务，用同一份 `dev/wasm/build.ps1` 编成 wasm 再跑。
首次编译约 20 秒（把 34 个核心源文件编进对象缓存），之后改代码再运行约 **2 秒**；
同一份代码重复运行直接命中缓存，几乎立即返回。

需要 Emscripten 在 PATH 里（或用 `EMXX` 环境变量指定 `em++.exe`）。
没有 Emscripten 时站点仍可访问，18 个预编译游戏照常玩，只是「运行代码」不可用。

**初学者：可以直接用自己电脑上的图片。** 工具栏点「本地图片」，选几张 PNG / JPG，
代码里按文件名读：

```cpp
Buffer img;
if (loadImage(img, "僵尸.png"))
    canvas.alphaBlend(img, 320, 240, 160);
```

图片不会上传到服务器（浏览器内部用 blob URL 交给运行时），关掉页面就没了。
代码会自动存在浏览器里，刷新后还能接着改；点「恢复示例」回到原始示例。

> 为什么不能随便开个静态服务器：页面用 SharedArrayBuffer 传像素，
> 浏览器要求跨源隔离（COOP/COEP 响应头），普通静态服务器不带这些头，页面会白屏。

### 想装到系统里（多工程共用）

```powershell
cmake -S . -B build -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF `
                     -DPA2D_BUILD_TOOLS=OFF -DPA2D_BUILD_EXTENSIONS=OFF
cmake --build build --config Release
cmake --install build --prefix C:/pa2d --config Release
```

之后在你的工程里 `find_package(pa2d REQUIRED)` + `target_link_libraries(你的程序 PRIVATE pa2d::pa2d)`，
配置时加 `-DCMAKE_PREFIX_PATH=C:/pa2d`。

> ⚠️ 这条路库和程序必须**同配置**（都 Release 或都 Debug），否则报 `LNK2038`。
> 第一节那条路没这个问题。