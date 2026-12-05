const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 for (const ex of ['demo','tour','game']) {
   await p.goto('https://prismarch.cn/new/playground/?ex='+ex,{waitUntil:'load',ignoreHTTPSErrors:true});
   await sleep(5000);
   const s=[];
   for(let i=0;i<3;i++){ await sleep(1200); s.push(await p.evaluate(()=>document.getElementById('pg-fps').textContent.trim())); }
   console.log(ex, JSON.stringify(s));
 }
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
