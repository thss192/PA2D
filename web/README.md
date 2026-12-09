# pa2d-web

把 PA2D 的**真实光栅核心**跑在浏览器里，作为 prismarch.cn `/new/` 的在线 Playground，
写代码、编译、直接在页面上看到运行结果——不依赖任何外部模型服务。

> 目标站点：`https://prismarch.cn/new/`（旧站保持可用，逐步替换）
>
> **本目录已并入 PA2D 主仓库**（`web/`）。所有命令以本目录为工作目录，
> 构建脚本用相对路径解析，不依赖本机绝对路径。
>
> 平台能力差异见 [`PORTING.md`](./PORTING.md)。
> 改完核心后 Web 端要更新哪些东西见 [`UPDATE.md`](./UPDATE.md)。

## 作者归属

**本目录（`web/`）下的全部代码由 DSH（AI 助手）生成与维护**，项目作者本人未直接编写。
`wasm/`、`site/`、`tools/` 均属此列。阅读或修改时请按「AI 产出」对待。

与之相对，`pa2d/`（桌面核心库）由项目作者手写。DSH 对其做过有限改动
（跨编译器适配、`arc_/edges_` 三态、`blend` 返回值修复等），
这些改动以 `// [dsh]` 注释就地标注，完整清单见 git 历史。

## 为什么可行（已验证）

PA2D 的绘制核心是纯 CPU 软光栅，平台相关的只有 4 个文件
（`window.cpp` / `draw_text.cpp` / `image_loader.cpp` / `version.cpp`）。
核心里的 617 处 AVX2 内联通过 **SIMDe** 映射到 wasm SIMD，不需要重写光栅算法。

实测（本机 32 核，同一份源码）：

| 项目 | 原生 AVX2 (MinGW g++ -O2) | wasm (em++ -O2 -msimd128) |
|---|---|---|
| 640×480 静态渲染 | 基线 | 与原生 **921600 个通道中仅 4 个差 1/255**（`rcp_ps` 近似差异） |
| 800×600 合成场景（24 圆 + 12 圆角矩形 + 三角 + alphaBlend） | 0.70 ms/帧 | **2.12 ms/帧**（≈3× 慢，约 470 fps） |

结论：交互式 60fps 完全够用；不需要服务器算力，也没有任意代码执行的沙箱风险。

## 目录

```
wasm/
  compat/            # Web 专有：win32_types.h（SIMD 垫片已提升到仓库根 compat/，与 ARM 共用）
  platform/          # Web 平台层：web_abi / loop_web / text_web / image_web / version_web
  runtime/           # worker.js（wasm 宿主）+ main.js（页面侧共享内存与输入）
  test/              # 渲染冒烟测试、基准、demo、tour
  build.ps1          # 一条命令构建 wasm
site/                # /new/ 静态站：首页、docs、playground
tools/               # ppm2png（PPM 转 PNG）/ serve.js（本地预览）
```

> 游乐场的编译服务（`server.py`、`build_*.sh`、nginx/systemd 配置）
> 属于部署侧，已移到 [`dev/server/`](../dev/server/)，不放在这里。

## 构建与验证

前置：Emscripten SDK、SIMDe 头文件。二者位置可用参数或环境变量覆盖
（默认：`C:\emsdk\upstream\emscripten\em++.exe`、与本仓库同级的 `simde\simde-master`）：

```powershell
# 渲染冒烟测试（产物落在 web/build/）
powershell -File .\wasm\build.ps1
cd build; node render_test.js; node ..\tools\ppm2png.js out.ppm out.png

# 基准
powershell -File .\wasm\build.ps1 -Test bench
node .\build\bench.js

# 自定义工具链位置
$env:EMXX  = "D:\emsdk\upstream\emscripten\em++.exe"
$env:SIMDE = "D:\libs\simde"
```

`build.ps1` 按目录取源文件（`../pa2d/src` 光栅核心 + `pa2d/src/platform/web` 平台后端），与 CMake 同一套结构
→ `em++ -O2 -msimd128 -std=c++17`。

## 当前状态（已上线）

`https://prismarch.cn/new/` 已经可用，旧站不受影响。

| 模块 | 状态 |
|---|---|
| wasm 核心（31 源文件 + SIMDe） | ✅ 与原生差异 4/921,600 通道 |
| `window_web.cpp`（事件、呈现、关闭） | ✅ 实测 60fps 稳定，鼠标/键盘/关闭均验证 |
| `text_web.cpp`（Canvas2D 真字体、CJK、斜体、换行） | ✅ |
| Worker + SharedArrayBuffer 运行时 | ✅ `render()` 节流、`waitForClose()` 不卡页面 |
| `/new/` 首页（互动游戏实验室 + 真实截图 + 下载区） | ✅ |
| `/new/docs/` 文档 | ✅ |
| `/new/docs/api/` 三类 API 参考（从旧版迁移，含速查表与示例） | ✅ 内容 100% 保留，旧页加迁移提示条 |
| `/new/playground/`（编辑器 + 行号 + 示例切换 + 诊断列表 + 片段插入 + 分享链接） | ✅ |
| `/new/examples/` 示例页（5 张卡片 → Playground / 首页试玩） | ✅ |
| `/new/devlog/` 开发日志（从旧版迁移） | ✅ 旧页带迁移条 |
| 图片管线（浏览器解码 → Buffer → 旋转/缩放/混合） | ✅ 实测 87k 像素、277 色 |
| 服务端编译服务（编辑后运行） | ✅ 实测 2.5s，按代码哈希缓存 |
| 编译安全（编译器降权 nobody、队列上限、include 检查） | ✅ |
| 首页互动实验室：打砖块游戏 ↔ 代码 tab，改完代码切回即编译运行 | ✅ 实测 |
| 实时帧率（首页 + Playground） | ✅ 500ms 采样，按真实绘帧计数 |
| 语法预检（`/new/api/check`，1.3s，自动提示行号） | ✅ 实测第 33 行缺分号直接提示 |
| 诊断定位（点条目跳行 + 行号标红）与片段插入 | ✅ |

## 站点与服务部署

```
本地                         服务器
site/                     →  /home/prismarch/new/        （静态站，COOP/COEP）
wasm/runtime/*.js         →  /home/prismarch/new/assets/runtime/
build/{demo,tour,image}.js|wasm →  /home/prismarch/new/assets/build/
site/assets/img/prism.png →  /home/prismarch/new/assets/img/
site/assets/shots/       →  /home/prismarch/new/assets/shots/      （桌面端真实截图）
site/assets/downloads/   →  /home/prismarch/new/assets/downloads/  （pa2d.h）
../dev/server/server.py      →  /opt/pa2d-web/server.py       （:8199，systemd pa2d-compile）
../dev/server/check_user.sh      →  /opt/pa2d-web/check_user.sh   （-fsyntax-only 语法预检）
../dev/server/build_core.sh      →  /opt/pa2d-web/                （预编译 libpa2d.a）
../dev/server/build_user.sh      →  /opt/pa2d-web/                （单文件编译 + 链接）
```

nginx（`/etc/nginx/conf.d/prismarch.conf`）：

```nginx
location ^~ /new/api/ {
    proxy_pass http://127.0.0.1:8199/;
    proxy_set_header X-Real-IP $remote_addr;
    proxy_read_timeout 180s;
    client_max_body_size 128k;
}
location ^~ /new/ {
    add_header Cross-Origin-Opener-Policy same-origin always;
    add_header Cross-Origin-Embedder-Policy require-corp always;
    try_files $uri $uri/ =404;
}
```

服务器上的 Emscripten 是 **3.1.35**（Python 3.6 能跑的最新 emsdk，装在 `/opt/emsdk`），
`libpa2d.a` 预编译一次，用户代码只编译 1 个文件再链接，所以单次编译约 2–3 秒。

编译器的运行方式：

```
systemd (root) → python server.py → setpriv --reuid=65534 → em++（nobody）
```

`nobody` 只能读 `/opt/pa2d-web` 和共享 Emscripten 缓存，写 `/tmp`，
因此即使有人在代码里 `#include` 服务器敏感文件也读不到；服务端另外拒绝绝对路径、
宏形式的 include 与 `../`，并限制同时排队 3 个编译任务、单 IP 每分钟 8 次。

## 首页互动实验室

`wasm/test/game.cpp` 是一个完整的打砖块小游戏（挡板、球、砖块、计分、三条命），
键盘 `← →` / `A D` 移动、空格发球与重开。

- 构建：`wasm/build.ps1 -Test game` → `build/game.{js,wasm}` → `site/assets/build/`
- 编辑器源码：同一份 `game.cpp` 复制成 `site/assets/game-src.txt`，首页 `fetch` 后填入编辑器，避免两份代码漂移
- 首页 hero 顶栏两个 tab：**游戏 / 代码**。切到「代码」直接改；切回「游戏」时若有改动，
  自动 `POST /new/api/compile`，成功后立即启动新 wasm；失败则留在代码页并把状态标红
- 「恢复示例」把编辑器还原成 `game.cpp`，再切回游戏会重新编译回原版
- 触摸设备用 `← → 发球` 按钮：`main.js` 新增 `key(vk, down)` 直接写共享内存的按键表，
  轻点会保持 130ms，避免按下/抬起落在同一帧之间而读不到
- 示例页用 `site/assets/shots/game.png` 作为卡片封面，并链接首页 `#lab` 与 `playground/?ex=game`
- **移动按时间算，不按帧算**：原生 `render()` 没有垂直同步，release 下循环一秒能跑几百上千次，
  按帧移动会让球瞬间飞过去。示例用 `steady_clock` 取 `dt`（上限 50ms），以 60fps 为基准缩放到 `k = dt * 60`，
  键盘移动和球速都乘 `k`；Web 端被运行时压到 ~60fps 时 `k ≈ 1`，两边手感一致

## 实时帧率

`wasm/runtime/main.js` 在每次真正画出新帧时计数（不是数 rAF），每 500ms 算一次并通过
`onFps` 回调上报；首页 hero 与 Playground 都显示 `xx fps` 胶囊标签。

实测（无头 Chrome + SwiftShader 软件光栅）：首页打砖块 54–60fps；Playground 的
`tour` 逐项巡览因为每帧重绘二十多段文字，软件渲染下只有 16–18fps，真实 GPU 会更高。
页面侧与运行时要用同样的 `getContext('2d', {alpha:false})` 参数，避免上下文参数被第一次调用固定。

## 语法预检（不用点运行就知道报错）

- `POST /new/api/check`：`check_user.sh` 用 `em++ -fsyntax-only`（不链接）检查，约 1.3s，
  服务端按代码 SHA-256 缓存 10 分钟
- Playground 在停止输入 1.2s 后自动检查（最短间隔 4s），编辑器上方出现红色提示条：
  `第 33 行：expected ';' after expression`；通过则自动收起
- 点「运行」真编译失败时，提示条显示第一条错误，并在下方生成诊断列表，点条目跳到对应行

## 编辑器体验（Playground）

- 语法预检：停止输入 1.2s 后自动请求 `/new/api/check`（最短间隔 4s），提示条显示第几行、什么错
- 诊断列表：预检和真编译失败都会生成可点击条目，点行号跳到编辑器对应行，gutter 行号标红
- 编译反馈：按钮进入「编译中…」并禁用；成功后显示 `编译 1.2 s` 或 `缓存命中`
- 编辑增强：Tab / Shift+Tab 缩进选中行，回车保持缩进且 `{` 后自动多两格，Ctrl+Enter 运行
- 片段按钮：圆 / 矩形 / 文字 / 线 / 渐变 / 键盘输入 / 主循环，按当前缩进插入到光标处
- 分享链接：`#code=<base64url>`，打开即载入，不经过服务器
- 移动端：右下角悬浮「运行」按钮，工具条单行横向滑动，画布与触摸键排在编辑器前面

## 性能实测（2026-12-07，优化后）

环境：800×600，headless Chrome（`--disable-gpu`，软件光栅）；C++ 侧数字由
`wasm/test/bench_split.cpp` 在 Node 22 的 V8 上跑 wasm 得到，60 帧取中位数。

**C++ 侧分层基准**

| 分段 | 优化前 | 优化后 | 说明 |
|---|---|---|---|
| 光栅（24 圆 + 12 圆角矩形 + 三角 + 贴图混合） | 2.22 ms | 2.22 ms | 未改动；与原生 0.78 ms 的差距来自 wasm SIMD 只有 128 位 |
| BGRA→RGBA 通道转换 | 2.40 ms | **0.29 ms** | 改为 `i8x16.shuffle`，一条指令 4 像素 |
| 整帧填充 + 逐像素拷贝 | 0.66 ms | **0** | 整帧覆盖时走快路径，跳过 scratch |
| **一帧合计** | **5.27 ms** | **2.51 ms** | 约 398 fps |

**浏览器实测（帧率被运行时压在 60 fps，因此用标量构建作灵敏探针）**

| 场景 | 优化前 | 优化后 |
|---|---|---|
| 首页（SIMD） | 60 fps（封顶） | 60 fps（封顶） |
| 首页（标量，`?nosimd=1`） | 34 fps | **46 fps** |
| tour（标量，文字密集） | 33 fps | **50 fps** |

**主线程上屏成本**（同一环境实测）：把 1.92 MB 帧拷进 `Uint8ClampedArray` 约 0.80 ms，
`putImageData` 约 0.20 ms。`ImageData` 不能包 `SharedArrayBuffer`，因此这一遍拷贝
在「SAB + 主线程上屏」架构下无法省略——若要继续优化，方向是让 worker 用
`OffscreenCanvas` 直接绘制再 `transferToImageBitmap`（主线程侧实测仅 0.10 ms）。

## 性能与移动端兼容

**Web 比原生慢的原因**（实测，800×600 打砖块）：

- wasm 没有 256 位 AVX2，SIMDe 只能映射到 128 位 `-msimd128`，栅格循环约为原生的 2–3 倍耗时
- 文字走 OffscreenCanvas 的 `fillText`，比 GDI 慢，`tour` 这种每帧二十多段文字的示例只有 16–18fps
- 每帧要经过 worker → 主线程 `copyBuf.set`（约 0.3ms）→ `putImageData`（约 0.9ms）→ 合成；
  这部分占比不大，`ImageData` 也不允许直接包 SharedArrayBuffer，拷贝省不掉
- Web 端本来就被运行时压在约 60fps（等主线程 ack），原生 `render()` 没有垂直同步会跑到几百上千帧，
  “原生更快”很大一部分是没限帧，而不是效率高
- 试过 `-O3`：与 `-O2` 帧率相同（41 vs 41），没必要换

**移动端**：

- 旧设备可能没有 WASM SIMD：站点会先用 `WebAssembly.validate` 探测，没有就自动加载 `*-scalar.*` 标量构建
  （`wasm/build.ps1 -Scalar`，服务端另有 `libpa2d-scalar.a`）；标量版约慢 25%，但能跑
- 用户提交的代码也会带 `simd` 标志：`POST /new/api/compile {code, simd:false}` 用标量库编译，
  缓存键区分 `|simd` / `|scalar`，不会互相覆盖
- 没有 SharedArrayBuffer 时不再白屏：状态栏和日志直接说明需要什么浏览器
- 窄屏（≤900px）把画布和触摸按钮排到编辑器前面，编辑器高度降到 300px；
  实测 412×915 下画布 y=188、按钮 y=484，不用滚动就能玩
- 画布下方有 `← / 发球 / →` 三个触摸键（桌面隐藏），轻点保持 130ms，长按持续移动
- 调试：`?nosimd=1` 强制走标量版，用来模拟旧浏览器

**没有 SharedArrayBuffer 的浏览器（QQ 浏览器、微信、旧 iOS）**：

- 新增「兼容模式」构建 `*-legacy.*`：Emscripten **Asyncify** 让 `render()` 每帧让出 worker 事件循环，
  帧用 `postMessage` 传（转移 ArrayBuffer），输入用 `postMessage` 回传，全程不需要共享内存
- 前端按能力自动选择：有 SAB → `game.js`；无 SAB 但有 SIMD → `game-scalar.js`；都没有 → `game-legacy.js`
- 服务端同样支持：`libpa2d-legacy.a`（`-DPA2D_LEGACY`），
  `POST /new/api/compile {code, mode:"legacy"}`，缓存键是 `code|mode`
- 代价：asyncify 插桩让同一场景大约再慢 2–3 倍（800×600 打砖块实测 6–19fps，取决于机器），
  wasm 体积 +60%；好处是 QQ 浏览器/微信里终于能跑起来
- 实测（Chrome 模拟无 SAB + Chrome 86 UA）：4 个示例全部运行、触摸键有效、用户改代码后能编译并运行

## 还没做

**平台能力差异见 [`PORTING.md`](./PORTING.md)**（逐函数核对生成的能力矩阵）。

- 菜单、图标、光标、窗口坐标、文件拖放：Web 端为 no-op，调用时在控制台打印一次警告。
  `createMenu()` / `createPopupMenu()` 返回 `nullptr` 而非假句柄，保证调用方判空逻辑正确。
- `setTextAntialias()`：Canvas2D 始终抗锯齿，开关不生效（已加警告）。
- `loadImage(resourceID)` 与内存加载：未实现。
- 旧站内容迁移：`/page/canvas_api|shape_api|window_api.html` 已迁移到 `/new/docs/api/`，
  `devLogs.html` 已迁移到 `/new/devlog/`（旧页底部均有可关闭的迁移提示条）。
  剩余：旧站首页的营销内容、`kenken` 游戏页。

## 约定

- 平台差异全部落在 `pa2d/src/platform/web/`（Web 后端与 win32 / posix / cocoa 平级）
- **不支持的能力必须"可见地失败"**：返回空值/`nullptr` 并在控制台警告，不允许静默 no-op
- 示例代码与站点共用一份源码，保证“文档里的代码能跑”

## API 参考迁移（已完成，脚本已移除）

早期用 `migrate-api.js` 把旧站 API 文档迁移成新版结构，
并借 `../dev/server/legacy_banner.py` 在旧页插入提示条。这一步已经做完，
相关脚本不再保留（需要时可在 git 历史里找到）。

## 首页资源

- `site/assets/shots/`：桌面端真实截图（`circle`、`chain`、`clock`、`multi-window.gif`），首页「真实运行效果」区使用，`loading="lazy"`
- `site/assets/downloads/pa2d.h`：公开头文件下载；Windows 示例包直接指向旧站 `/pa2d-1.0.0-beta1.exe`
