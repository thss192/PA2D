const fs=require('fs');
let m=fs.readFileSync('wasm/runtime/main.js','utf8');
m=m.replace("      if (m.title) document.title = `${m.title} ¡¤ PA2D Playground`;\n","");
fs.writeFileSync('wasm/runtime/main.js',m);
let p=fs.readFileSync('site/assets/playground.js','utf8');
p=p.split("./assets/build/").join("../assets/build/").replace("fetch('./api/compile'","fetch('../api/compile'");
fs.writeFileSync('site/assets/playground.js',p);
console.log('patched');
