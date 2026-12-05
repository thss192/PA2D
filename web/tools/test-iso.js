const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 await p.goto('https://prismarch.cn/new/playground/?ex=tour',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(4000);
 const res=await p.evaluate(async()=>{
   const mod=await import('/new/assets/runtime/main.js');
   const c=document.createElement('canvas'); c.width=800; c.height=600;
   c.style.cssText='position:fixed;left:-2000px;top:0;width:800px;height:600px';
   document.body.appendChild(c);
   let samples=[];
   const run=await mod.startPlayground({canvas:c,status:null,jsUrl:'/new/assets/build/game.js',wasmUrl:'/new/assets/build/game.wasm',assets:[],onLog:()=>{},onFps:f=>samples.push(f)});
   await new Promise(r=>setTimeout(r,4000));
   run.stop();
   return {samples:samples.slice(-5), existing:document.getElementById('pg-fps').textContent.trim()};
 });
 console.log(JSON.stringify(res));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
