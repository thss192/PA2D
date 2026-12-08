# 游乐场编译服务（部署侧）

官网 playground 的「运行代码」靠这台服务：浏览器把 C++ 源码 POST 过来，
服务端用 Emscripten 编译成 wasm 再返回。它不是库的一部分，也不面向库的
使用者，所以放在 `dev/` 下。

## 内容

| 文件 | 作用 |
|---|---|
| `server.py` | HTTP 服务（`/check` 语法预检、`/compile` 编译、`/build/*` 产物） |
| `check_user.sh` | `-fsyntax-only` 语法检查，给编辑器做实时预检 |
| `build_user.sh` | 单文件编译 + 链接 |
| `build_core.sh` / `build_core_scalar.sh` / `build_core_legacy.sh` | 预编译 libpa2d.a 的三种变体 |
| `pa2d-compile.service` | systemd 单元（`Restart=always`，监听 :8199） |
| `nginx_insert.conf` | 反向代理片段（`/new/api/` → `127.0.0.1:8199/`） |
| `legacy_banner*.py`、`patch.py`、`mkpayload.js`、`payload.json` | 早期迁移旧站时的一次性工具，保留备查 |

## 部署位置

服务器上对应 `/opt/pa2d-web/`：

```
dev/server/server.py          →  /opt/pa2d-web/server.py       （:8199，systemd pa2d-compile）
dev/server/check_user.sh      →  /opt/pa2d-web/check_user.sh   （-fsyntax-only 语法预检）
dev/server/build_core.sh      →  /opt/pa2d-web/                （预编译 libpa2d.a）
dev/server/build_user.sh      →  /opt/pa2d-web/                （单文件编译 + 链接）
```

运行链路：`systemd (root) → python server.py → setpriv --reuid=65534 → em++（nobody）`

`server.py` 里有两处缓存需要注意：

- `/check` 的失败结果会按源码哈希缓存 **600 秒**。改了头文件后旧结果还会
  生效一段时间，排查时容易误判 —— 重启服务即可清掉。
- `/compile` 的产物按源码 + 模式哈希缓存在 `EM_CACHE` 下。

## 依赖

服务器上还需要两份**不随仓库分发**的东西（都在 `.gitignore` 里）：

- `/opt/pa2d-web/pa2d/include/pa2d.h` —— 库的头文件，随协议变更需要手工同步
- `/opt/pa2d-web/simde/` —— SIMDe

这两处是部署时的手工同步点：改了 `pa2d.h` 就要记得更新服务器上的副本，
否则 playground 会拒绝使用新接口的代码（表现为「unknown type name ...」）。