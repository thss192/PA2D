# 平台支持矩阵

> 本文按各平台实际实现（`pa2d/src/platform/*`）逐项核对，不是推测。
> 最后更新：新增 macOS 后端时。

## 一句话

**用 `Loop` + `Canvas` 写的代码，四个平台都能跑。**
`Window`（菜单、光标、多窗口、拖放、剪贴板）只在 Windows 提供——不是"不支持"，
而是这一层不属于可移植协议。

> 三层各自的职责边界、可移植性契约、以及多窗口共享画布的线程规则，见
> [LAYERS.md](LAYERS.md)。

## 一、平台与后端

| 平台 | 后端目录 | 主循环 | 依赖 |
| --- | --- | --- | --- |
| Windows | `src/platform/win32` | 真实窗口（Win32 + 消息线程） | 系统自带（GDI+ / WIC / Win32） |
| Linux | `src/platform/posix` | 无窗口（离屏渲染） | FreeType、fontconfig、libpng |
| macOS | `src/platform/posix` + `cocoa` | **Cocoa 真实窗口** | 同 Linux，经 Homebrew；另加系统 Cocoa 框架 |
| WebAssembly | `pa2d/src/platform/web` | 页面画布 | Emscripten、SIMDe |

macOS 复用 Linux 的文字/图片/版本实现（posix），但主循环换成了 Cocoa 真窗口；Linux 保持无窗口。

## 二、能力对照

| 能力 | Windows | Linux | macOS | Web |
| --- | --- | --- | --- | --- |
| 全部绘制（图形/混合/变换） | ✅ | ✅ | ✅ | ✅ |
| 文字排版（换行/居中/自适应字号） | ✅ 同一份代码 | ✅ | ✅ | ✅ |
| 字形光栅化 | GDI+ | FreeType | FreeType | Canvas2D |
| 文字旋转 | ✅ | ❌ | ❌ | ✅ |
| 关闭抗锯齿 `setTextAntialias(false)` | ✅ | ❌ | ❌ | ❌ |
| 图片：PNG | ✅ | ✅ | ✅ | ✅ |
| 图片：JPEG / GIF / BMP / TIFF | ✅ (WIC) | ❌ | ❌ | ⚠️ 浏览器支持，但受资产预登记限制 |
| 图片：资源 ID 形式 | ✅ | ❌ | ❌ | ❌ |
| 窗口（`Loop`） | ✅ | ❌ | ✅ | ✅ |
| 键盘 / 鼠标输入 | ✅ | ❌ 恒为假 | ✅（`Loop::Input`） | ✅（画布聚焦时） |
| 帧率控制 `setFps` | ✅ | ✅ | ✅ | 受页面刷新率约束 |

## 三、SIMD 与硬件要求

库的光栅核心是照 **AVX2 intrinsics** 写的。

| 架构 | 策略 | 构建要求 |
| --- | --- | --- |
| x86_64（Windows / Linux / Intel Mac） | 原生 AVX2 | 运行时要求 CPU 支持 AVX2（Intel Haswell 2013+ / AMD Excavator 2015+），不支持则启动即报错退出 |
| ARM（Apple Silicon 等） | SIMDe 把 256 位运算映射到 NEON | 需 `-DPA2D_SIMDE_DIR=<simde 仓库>` |
| WebAssembly | SIMDe → 128 位 wasm SIMD | 由 `dev/wasm/build.ps1` 处理 |

`compat/` 下的 `immintrin.h` / `emmintrin.h` / `xmmintrin.h` 是这套路由的入口：
构建系统把该目录放到 include 路径前，并定义 `PA2D_USE_SIMDE`。

## 四、构建方式

### Windows

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

### Linux

```bash
sudo apt install cmake ninja-build g++ pkg-config \
    libfreetype-dev libfontconfig1-dev libpng-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bin/render_smoke        # 渲染冒烟测试
```

### macOS

```bash
brew install freetype fontconfig libpng pkgconf
git clone --depth 1 https://github.com/simd-everywhere/simde.git ../simde

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DPA2D_SIMDE_DIR=../simde
cmake --build build
./build/bin/render_smoke
```

Apple Silicon 必须带 `-DPA2D_SIMDE_DIR`；Intel Mac 可以不传（走原生 AVX2）。

### WebAssembly

见 [dev/website/README.md](../dev/website/README.md) 与 `dev/wasm/build.ps1`。

## 五、在无窗口平台上出图

`Loop` 在没有显示器时不会画到任何地方。两个办法：

**一、直接对 Canvas 操作**（最简单）

```cpp
Canvas canvas(800, 600);
canvas.clear(White);
canvas.textCentered(400, 300, "Hello", 32, Black);
// 自己把 canvas.getBuffer() 存成文件
```

**二、让 Loop 导出帧**（适合跑一段动画后检查结果）

```bash
PA2D_DUMP_FRAMES=/tmp/frames ./my_app    # 每帧写成 PPM
```

## 六、已知限制

| 限制 | 影响平台 | 说明 |
| --- | --- | --- |
| 无窗口 | Linux | 想显示画面需要自己做集成；本库只负责离屏渲染 |
| 只支持 PNG | Linux / macOS | 其它格式返回 `false` 并在 stderr 说明原因，不会静默失败 |
| 无文字旋转 | Linux / macOS | 遇到 `FontStyle::rotation()` 时按 0 度绘制并提示一次 |
| `setTextAntialias` 无效 | 除 Windows 外 | FreeType 与 Canvas2D 都是灰度/亚像素光栅 |
| 输入恒为假 | Linux | 没有窗口就没有输入设备（macOS 的 `Loop::Input` 可用） |
| 中文标点禁则已实现 | 全平台 | 行首禁则字符会随上一行末字一起下移 |

## 七、验证方式

CI 在每次推送时跑五个构建：

| Job | 环境 | 验证内容 |
| --- | --- | --- |
| `build-msvc` | Windows × {x64, Win32} × {Release, Debug} | 全量构建 + BOM 检查 + 产物存在 |
| `build-mingw` | MSYS2 UCRT64 | 跨编译器回归 |
| `build-wasm` | Emscripten | 四个示例的 SIMD / 标量 / legacy 三种变体 |
| `build-linux` | Ubuntu | 全量构建 + `render_smoke` + `loop_smoke` |
| `build-macos` | macOS (Apple Silicon) | 全量构建 + `render_smoke` + `loop_smoke`（真实窗口） |

`render_smoke`（`dev/tests/render_smoke.cpp`）是跨平台的渲染冒烟测试：
画图形与文字后统计非背景像素，用可断言的阈值确认渲染真的产出了内容。
