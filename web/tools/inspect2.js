const fs=require('fs');
const s=fs.readFileSync('build/demo.js','utf8');
for (const k of ['calledRun','callMain','function run','noInitialRun','instantiateAsync','WebAssembly.instantiate','wasmBinaryFile="','fetch(']) {
  let i=-1,n=0;
  while((i=s.indexOf(k,i+1))>=0 && n<2){ console.log('---',k,'@',i,':',s.slice(Math.max(0,i-150),i+150).replace(/\n/g,' ')); n++; }
}
