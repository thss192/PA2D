const fs=require('fs');
const s=fs.readFileSync('build/demo.js','utf8');
console.log('size',s.length);
for (const k of ['ENVIRONMENT_IS_WORKER','importScripts','onExit','onAbort','wasmBinaryFile','locateFile','document.']) {
  const i=s.indexOf(k);
  console.log(k, i, i>=0? s.slice(Math.max(0,i-120), i+120).replace(/\n/g,' '):'');
}
