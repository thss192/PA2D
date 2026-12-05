const fs = require('fs');
const s = fs.readFileSync('site/assets/playground.js', 'utf8');
const names = ['lastCheckErrors', 'check-fix', 'aiEnabled', 'aiSend', 'aiInput', 'aiLog', 'aiMeta',
  'sendChat', 'enableAi', 'clearChat', 'compiling', 'runBtn', 'buildInfo', 'paintMarks'];
for (const t of names) {
  const n = s.split(t).length - 1;
  console.log(t, n);
}
// 语法解析检查
try {
  new Function(s.replace(/^\s*import .*$/gm, ''));
  console.log('syntax OK');
} catch (e) {
  console.log('syntax ERR', e.message);
}