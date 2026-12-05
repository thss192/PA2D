const fs=require('fs'); const s=fs.readFileSync('build/demo.js','utf8');
const i=s.indexOf('async function run()');
console.log(s.slice(i, i+700));
console.log('=== tail ===');
console.log(s.slice(-700));
