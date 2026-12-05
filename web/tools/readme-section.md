## API 参考迁移

`tools/migrate-api.js` 用无头浏览器打开旧页，取 `.api-content-container`，把代码块里的行号表换成普通 `<pre><code>`（保留 hljs 着色 span），重写站内链接，再套新版 shell 生成 `site/docs/api/{canvas,shape,window}.html`。

旧页通过 `server/legacy_banner.py` 在 `</body>` 前插入一条可关闭的底部提示条，不改变原内容；回滚时删掉该 div 即可。

## 首页资源

- `site/assets/shots/`：桌面端真实截图（`circle`、`chain`、`clock`、`multi-window.gif`），首页「真实运行效果」区使用，`loading="lazy"`
- `site/assets/downloads/pa2d.h`：公开头文件下载；Windows 示例包直接指向旧站 `/pa2d-1.0.0-beta1.exe`