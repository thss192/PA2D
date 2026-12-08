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
静态站  web/site/          ──►  prismarch.cn/new/   （服务器 /home/prismarch/new/）
  assets/runtime/               wasm 宿主：worker.js / main.js
  assets/build/                 预编译演示：demo / tour / game / image
  assets/playground.js          页面逻辑

编译服务  dev/server/      ──►  服务器 /opt/pa2d-web/  （端口 8199）
  浏览器 POST 源码 → em++ → 返回 wasm
  编译时链接预编译好的 libpa2d*.a

CI  build-wasm 任务        ──►  只验证"能编译"，不产出站点文件
```

nginx 把 `/new/api/` 反代到 `127.0.0.1:8199`，`/new/` 直接取静态文件。

---

## 二、核心代码的两条投递路径

### 路径 A：预编译演示（占大头）

`web/wasm/build.ps1` 把核心**直接编进每个 demo 的 wasm**：

```
pa2d/src/buffer.cpp
pa2d/src/canvas.cpp
pa2d/src/draw/*.cpp          ← 改这里最常触发重建
pa2d/src/geometry/*.cpp
pa2d/src/internal/blend_utils.cpp
+ web/wasm/platform/*.cpp    ← Web 平台层
+ web/wasm/test/<demo>.cpp   ← 演示本身的代码
                ↓ em++
web/site/assets/build/<demo><后缀>.js + .wasm
```

每个 demo 都**静态包含一份完整核心**，所以核心一改，所有 demo 都要重编。

### 路径 B：playground 的用户代码

用户代码在服务器上编译，链接预编译的静态库：

```
build_core.sh         → libpa2d.a            (simd)
build_core_scalar.sh  → libpa2d-scalar.a     (无 wasm SIMD)
build_core_legacy.sh  → libpa2d-legacy.a     (无 SharedArrayBuffer)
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
| `build` | 4 个 demo × 3 变体，逐个调 `web/wasm/build.ps1` |
| `upload` | rsync 站点 `web/site/` → `/home/prismarch/new/`；<br>rsync 核心源码 + 平台层 + compat → `/opt/pa2d-web/` |
| `libs` | ssh 执行三个 `build_core*.sh`，重启 `pa2d-compile` |
| `all` | build → upload → libs → check |

`check` 的判据是**文件时间**：最新核心源码 vs 产物时间。够用但不严谨
（`git checkout` 会让时间失真），所以它只作为提醒，不阻止操作。

---

## 五、已知缺口

**① 没有自动化钩子**

`check` 只能手动跑。核心修改提交后，没人会记得去重建 Web 产物。
可以考虑在 CI 里加一步，但 CI 跑在干净环境里，产物不入库
（`web/site/assets/build/` 在 `.gitignore` 里），所以只能做"能否编译"的验证，
做不了"产物是否最新"的检查。

**② 部署产物里有源码找不到的项**

```
site/assets/build/kaleidoscope.wasm   ← 仓库里没有对应源码
site/assets/build/game-loop.wasm      ← 仓库里没有对应源码
```

这两个是早期会话留下的产物，源码从未提交。`sync-web.ps1 -Only check`
会把它们列为"孤儿产物"并警告 —— 重建不会动它们，但也没法重新生成。

**③ 站点产物不在版本控制里**

```gitignore
web/site/assets/build/     # .js/.wasm 是编译输出
web/server2/               # 服务端副本
```

所以产物只有本机和服务器两份，没有历史，出问题只能重编。

**④ 执行策略**

Windows 默认 `RemoteSigned`，直接运行 `.ps1` 会被拒。
用 `powershell -ExecutionPolicy Bypass -File ...` 或先 `Unblock-File`。

---

## 六、手工流程（不想用脚本时）

```powershell
# 1. 重建四个 demo 的三个变体
cd web/wasm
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
rsync -az platform/ root@<server>:/opt/pa2d-web/wasm/platform/
ssh root@<server> "cd /opt/pa2d-web && bash build_core.sh && bash build_core_scalar.sh && bash build_core_legacy.sh && systemctl restart pa2d-compile"

# 4. 验证
#    打开 https://prismarch.cn/new/ 看演示页
#    playground 里跑一段用新接口的代码
```