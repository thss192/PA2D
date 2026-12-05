const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 await p.goto('https://prismarch.cn/new/playground/?ex=tour',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 const r=await p.evaluate(async()=>{
   let n=0; const t0=performance.now();
   await new Promise(res=>{function f(){n++; if(performance.now()-t0<2000) requestAnimationFrame(f); else res();} requestAnimationFrame(f);});
   return {rafFps: Math.round(n*1000/(performance.now()-t0)), fpsLabel: document.getElementById('pg-fps').textContent.trim(),
           canvas:[document.getElementById('screen').width, document.getElementById('screen').height],
           dpr: devicePixelRatio};
 });
 console.log(JSON.stringify(r));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
