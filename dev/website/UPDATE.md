# Web 端如何更新

改动 `pa2d/src/**`（绘图核心）之后，Web 端有四处需要更新。**漏任何一处，
网页上都会继续跑旧核心** —— 表现就是"我明明修了锯齿，网页上还有"。

一键脚本：

```powershell
powershell -ExecutionPolicy Bypass -File dev/tools/sync-web.ps1            # 只检查状态
powershell -ExecutionPolicy Bypass -File dev/tools/sync-web.ps1 -Only build   # 重建演示
powershell -ExecutionPolicy Bypass -File dev/tools/sync-web.ps1 -Only all     # 全流程
```

---

## 一、三层结构

```
静态站  dev/website/site/          ──►  prismarch.cn/new/   （服务器 /home/prismarch/new/）
  assets/runtime/               wasm 宿主：worker.js / main.js
  assets/build/                 预编译演示：demo / tour / game / image
  assets/playground.js          页面逻辑

编译服务  dev/website/server/      ──►  服务器 /opt/pa2d-web2/  （端口 8199）
  浏览器 POST 源码 → em++ → 返回 wasm
  编译时链接预编译好的 libpa2d*.a

CI  build-wasm 任务        ──►  只验证"能编译"，不产出站点文件
```

nginx 把 `/new/api/` 反代到 `127.0.0.1:8199`，`/new/` 直接取静态文件。

> **注意**：服务器上同时存在 `/opt/pa2d-web`（旧）和 `/opt/pa2d-web2`（在用）。
> systemd 单元 `pa2d-compile` 的 `ExecStart` 写的是 `/opt/pa2d-web2/server.py`，
> 对应的构建脚本是 `build_core.sh`。改错目录会出现"库更新了但行为没变"。

---

## 二、核心代码的两条投递路径

### 路径 A：预编译演示（占大头）

`dev/wasm/build.ps1` 把核心**直接编进每个 demo 的 wasm**：

```
pa2d/src/buffer.cpp
pa2d/src/canvas.cpp
pa2d/src/draw/*.cpp          ← 改这里最常触发重建
pa2d/src/geometry/*.cpp
pa2d/src/internal/blend_utils.cpp
+ pa2d/src/platform/web/*.cpp ← Web 平台层（与 win32/posix/cocoa 平级）
+ dev/wasm/test/<demo>.cpp   ← 演示本身的代码
                ↓ em++
dev/website/site/assets/build/<demo><后缀>.js + .wasm
```

每个 demo 都**静态包含一份完整核心**，所以核心一改，所有 demo 都要重编。

### 路径 B：playground 的用户代码

用户代码在服务器上编译，链接预编译的静态库：

```
build_core.sh simd     → libpa2d.a            (simd)
build_core.sh scalar   → libpa2d-scalar.a     (无 wasm SIMD)
build_core.sh legacy   → libpa2d-legacy.a     (无 SharedArrayBuffer)
```

核心改动后必须重建这三个库，否则 playground 里跑的还是旧行为。

### 变体后缀（站点按浏览器能力自动选）

```javascript
// playground.js
const suffix = !CAP.sab ? '-legacy' : CAP.simd ? '' : '-scalar';
return `../assets/build/${id}${suffix}.${ext}`;
```

| 变体 | 后缀 | 触发条件 | 编译开关 |
|---|---|---|---|
| simd | 无 | 默认 | `-msimd128` |
| scalar | `-scalar` | 浏览器不支持 wasm SIMD | 无 SIMD 开关 |
| legacy | `-legacy` | 浏览器不支持 SharedArrayBuffer | `-DPA2D_LEGACY=1 -sASYNCIFY=1` |

---

## 三、改动核心后必须做的四件事

| # | 操作 | 漏做的后果 |
|---|---|---|
| 1 | **重建站点演示**（4 个 demo × 3 变体） | 演示页仍是旧渲染 |
| 2 | **服务器上重建 3 个静态库** | playground 里用户代码仍是旧行为 |
| 3 | **同步服务器上的源码副本** | 下次重建又编回旧代码 |
| 4 | **改了 `pa2d.h` 就同步头文件副本** | playground 报 `unknown type name` |

第 3 条容易被忽略：服务器上的 `/opt/pa2d-web/pa2d/src/` 是**仓库的一份拷贝**，
`build_core.sh` 用它编译。只传 `.a` 不传源码，下次重建就回到旧代码。

第 4 条的报错很隐蔽 —— 用户代码用了新接口，服务端头文件还是旧的，
编译报 `unknown type name 'xxx'`，看起来像用户写错了。

---

## 四、脚本做了什么

`dev/tools/sync-web.ps1`

| 模式 | 动作 |
|---|---|
| `check`（默认） | 比较产物时间与最新核心源码；列出过期/缺失/孤儿产物 |
| `build` | 4 个 demo × 3 变体，逐个调 `dev/wasm/build.ps1` |
| `upload` | rsync 站点 `dev/website/site/` → `/home/prismarch/new/`；<br>rsync 核心源码 + 平台层 + compat → `/opt/pa2d-web/` |
| `libs` | ssh 执行三次 `build_core.sh`，重启 `pa2d-compile` |
| `all` | build → upload → libs → check |

`check` 的判据是**文件时间**：最新核心源码 vs 产物时间。够用但不严谨
（`git checkout` 会让时间失真），所以它只作为提醒，不阻止操作。

---

## 五、已知缺口

**① 没有自动化钩子**

`check` 只能手动跑。核心修改提交后，没人会记得去重建 Web 产物。
可以考虑在 CI 里加一步，但 CI 跑在干净环境里，产物不入库
（`dev/website/site/assets/build/` 在 `.gitignore` 里），所以只能做"能否编译"的验证，
做不了"产物是否最新"的检查。

**② 孤儿产物（已解决）**

早期 `kaleidoscope.wasm` 与 `game-loop.wasm` 在站点上但仓库里没有源码，
是首页还是万花筒那版留下的产物。现已补齐：

```
dev/wasm/test/kaleidoscope.cpp   万花筒：镜像花形 + 键盘调参 + 三种混合模式
dev/wasm/test/game-loop.cpp      Loop API 冒烟：连续出帧
```

两者只出默认（simd）变体（页面直接引用 base 名，没有后缀切换），
在 `sync-web.ps1` 里由 `$extraDemos` 单独列出。

> 万花筒原来用 `run.param(i, v)` 这条实时参数通道（wasm 侧 import
> `pa2d_js_param`），首页换成打砖块后这条通道已经被移除。重写版改用键盘
> 调参，不再依赖它。

**③ 站点产物不在版本控制里**

```gitignore
dev/website/site/assets/build/     # .js/.wasm 是编译输出
dev/website/server/                # 服务端脚本（唯一来源）
```

所以产物只有本机和服务器两份，没有历史，出问题只能重编。

**④ 执行策略**

Windows 默认 `RemoteSigned`，直接运行 `.ps1` 会被拒。
用 `powershell -ExecutionPolicy Bypass -File ...` 或先 `Unblock-File`。

---

## 六、手工流程（不想用脚本时）

```powershell
# 1. 重建四个 demo 的三个变体
cd dev/wasm
foreach ($d in 'demo','tour','game','image') {
    .\build.ps1 -Test $d -Out "..\site\assets\build\$d.js"
    .\build.ps1 -Test $d -Out "..\site\assets\build\$d-scalar.js" -Scalar
    .\build.ps1 -Test $d -Out "..\site\assets\build\$d-legacy.js" -Legacy
}

# 2. 上传站点
rsync -az ../site/ root@<server>:/home/prismarch/new/

# 3. 同步核心源码并重建库
rsync -az ../pa2d/src/ root@<server>:/opt/pa2d-web/pa2d/src/
rsync -az ../pa2d/include/ root@<server>:/opt/pa2d-web/pa2d/include/
# 平台层已在 pa2d/src 里，跟着上一行一起上传，不再单独同步
ssh root@<server> "cd /opt/pa2d-web && bash build_core.sh && bash build_core_scalar.sh && bash build_core_legacy.sh && systemctl restart pa2d-compile"

# 4. 验证
#    打开 https://prismarch.cn/new/ 看演示页
#    playground 里跑一段用新接口的代码
```
---

## 七、写这个脚本时踩到的坑

**① PowerShell 往原生进程 stdin 写字符串会补 CRLF**

最初用 `$script | ssh host 'bash -s'` 送远端脚本，结果远端每行末尾多一个 `\r`：

```
systemctl restart pa2d-compile
→ Invalid unit name "pa2d-compile\r" was escaped as "pa2d-compile\x0d"
```

`-replace "\r"` 也没用，因为 CRLF 是 PowerShell 在**写 stdin 时**加的。
改成 base64 走命令行参数（全程无换行）才彻底解决。

**② PowerShell 管道会转码二进制**

`tar -czf - ... | ssh ...` 在 PowerShell 5.1 里会把 tar 流当字符串转码，产物损坏。
必须用 `cmd /c "tar ... | ssh ..."` 让管道留在 cmd 层。

**③ 双引号 here-string 里的 `$(...)` 会被本地执行**

```powershell
$remote = @"
for i in 1 2 3; do st=$(systemctl is-active x); done
"@
```

`$(systemctl ...)` 会被 **PowerShell 本地**执行（在 Windows 上跑 systemctl）。
远端脚本一律用单引号 here-string `@'...'@`，需要插值的地方用 `.Replace()`。

**④ 平台层的 include 不要依赖目录层级（现已被架构收敛根治）**

原来 `pa2d/src/platform/web/text_web.cpp` 用的是 `#include "../../../pa2d/include/draw_text.h"`，
只在仓库布局下成立；服务器把平台层放在别的路径，相对层级就断了，编译直接失败。

当时改成 `#include "draw_text.h"`，靠 `-I pa2d/include` 解析 —— 这一条现在仍然有效，
而且 Web 平台层已迁入 `pa2d/src/platform/web/`，与 win32 / posix / cocoa 平级，
所有 include 都是裸文件名。**路径不再假设任何目录深度。**

**⑤ `systemctl is-active` 紧跟 `restart` 会读到瞬时状态**

`restart` 是异步的，紧接着查可能拿到 `deactivating`。脚本里改成重试 5 次，
并且最终状态**只打印不判定**——库文件时间才是真正的凭据。
