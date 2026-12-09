# 编译服务（部署端）

这个目录是 **服务器上 `/opt/pa2d-web2/` 的完整内容**，也是它在仓库里的唯一来源。

```
dev/website/server/
    server.py               ← 编译服务本体（HTTP :8199）
    build_core.sh           ← 构建三个静态库变体（参数：simd | scalar | legacy）
    build_user.sh           ← 编译用户提交的代码
    check_user.sh           ← 只做语法检查（playground 的即时提示）
    run_all.sh              ← 一次重建三个变体
    hello_loop.cpp          ← 自检程序：验证服务能编出可运行的 wasm
    pa2d-compile.service    ← systemd 单元
    nginx_insert.conf       ← nginx 的两条 location 片段
```

> 历史上这里有两代部署（`/opt/pa2d-web` 与 `/opt/pa2d-web2`），脚本名带 `_v2` 后缀。
> 已合并为一套：旧目录与和旧脚本全部删除，只保留线上正在运行的那一版。
> 需要旧代码请查 git 历史。

## 一次完整部署

```bash
# 1. 同步（仓库根目录执行，或直接用 dev/tools/sync-web.ps1 -Only upload）
rsync -az dev/website/server/  root@<server>:/opt/pa2d-web2/
rsync -az pa2d/        root@<server>:/opt/pa2d-web2/pa2d/
rsync -az compat/      root@<server>:/opt/pa2d-web2/compat/

# 2. 重建三个静态库并重启服务
ssh root@<server> "cd /opt/pa2d-web2 && bash run_all.sh && systemctl restart pa2d-compile"

# 3. 验证
ssh root@<server> "systemctl is-active pa2d-compile"
curl -s -X POST https://<域名>/new/api/compile \
     -H 'content-type: application/json' \
     -d '{"code":"#include <pa2d.h>\nint main(){ return 0; }","mode":"simd"}'
```

## 依赖（服务器上）

| 依赖 | 位置 |
|---|---|
| Emscripten | `/opt/emsdk`（`build_core.sh` 会 `source emsdk_env.sh`） |
| SIMDe | `/opt/pa2d-web/simde`（与旧部署共用一份） |
| 缓存 | `/opt/pa2d-web/cache`（由 systemd 的 `EM_CACHE` 指定） |

## systemd

```bash
cp pa2d-compile.service /etc/systemd/system/
systemctl daemon-reload
systemctl enable --now pa2d-compile
```

## nginx

把 `nginx_insert.conf` 里的两条 `location` 放进站点 server 块：

- `^~ /new/api/` → 反代到 `127.0.0.1:8199`
- `^~ /new/` → 静态目录，带 COOP/COEP 头（SharedArrayBuffer 需要）

## 修改脚本名的注意事项

`server.py` 里用常量指向脚本文件：

```python
BUILD_SCRIPT = os.path.join(WORK_DIR, "build_user.sh")
CHECK_SCRIPT = os.path.join(WORK_DIR, "check_user.sh")
```

改脚本文件名时这两处必须同步，否则 playground 会以「编译失败」的形式报错，
而真实原因在服务端日志里。