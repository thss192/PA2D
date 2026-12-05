const fs=require('fs');
let s=fs.readFileSync('README.prefix.txt','utf8');
s+='\n## API 参考迁移\n\n';
s+='`tools/migrate-api.js` 用无头浏览器打开旧页，取 `.api-content-container`，把代码块里的行号表换成普通 `<pre><code>`（保留 hljs 着色 span），重写站内链接，再套新版 shell 生成 `site/docs/api/{canvas,shape,window}.html`。\n\n';
s+='旧页通过 `server/legacy_banner.py` 在 `</body>` 前插入一条可关闭的底部提示条，不改变原内容；回滚时删掉该 div 即可。\n';
fs.writeFileSync('README.md',s,'utf8');
fs.unlinkSync('README.prefix.txt');
console.log('rewritten',s.length);
