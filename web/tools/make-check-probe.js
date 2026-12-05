const fs = require('fs');
const code = fs.readFileSync('site/assets/game-src.txt', 'utf8');
fs.writeFileSync('tools/check-probe.json', JSON.stringify({ code }));
console.log('bytes', code.length);