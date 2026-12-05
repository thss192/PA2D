const fs = require('fs');

const files = ['site/index.html', 'site/docs/index.html', 'site/examples/index.html', 'site/playground/index.html'];
for (const f of files) {
  let s = fs.readFileSync(f, 'utf8');
  if (s.includes('devlog/')) { console.log('skip', f); continue; }
  const sub = f === 'site/index.html'
    ? '<a href="./devlog/">开发日志</a>'
    : '<a href="../devlog/">开发日志</a>';
  const out = s.replace(/(<a href="[^"]*">旧版站点<\/a>)/, sub + '$1');
  if (out === s) { console.log('no match', f); continue; }
  fs.writeFileSync(f, out, 'utf8');
  console.log('ok', f);
}

let t = fs.readFileSync('tools/migrate-api.js', 'utf8');
if (!t.includes('devlog')) {
  t = t.replace('<a href="/">旧版站点</a>', '<a href="../../devlog/">开发日志</a><a href="/">旧版站点</a>');
  fs.writeFileSync('tools/migrate-api.js', t, 'utf8');
  console.log('template updated');
} else {
  console.log('template already has devlog');
}