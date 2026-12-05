const fs=require('fs'); const s=fs.readFileSync('build/demo.js','utf8');
for (const k of ['function postRun','function callMain','_main(','Module["_main"]','mainArgs']) {
  const i=s.indexOf(k);
  console.log('###',k,i);
  if(i>=0) console.log(s.slice(Math.max(0,i-80), i+420).replace(/\n/g,' '));
}
