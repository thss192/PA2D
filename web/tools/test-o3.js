const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/new/docs/',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(async()=>{
  const mod=await import('/new/assets/runtime/main.js');
  const run=async(label,js,wasm)=>{
   const c=document.createElement('canvas');c.width=800;c.height=600;c.style.cssText='position:fixed;left:-2000px;top:0';document.body.appendChild(c);
   const fps=[];
   const h=await mod.startPlayground({canvas:c,status:null,jsUrl:js,wasmUrl:wasm,assets:[],onLog:()=>{},onFps:f=>fps.push(f)});
   await new Promise(r=>setTimeout(r,4000));h.stop();c.remove();
   return {label,fps:fps.slice(-3)};
  };
  return [await run('O2','/new/assets/build/game.js','/new/assets/build/game.wasm'),await run('O3','/new/assets/build/game-o3.js','/new/assets/build/game-o3.wasm')];
 });
 console.log(JSON.stringify(r));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
