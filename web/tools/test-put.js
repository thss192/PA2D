const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 await p.goto('https://prismarch.cn/new/playground/?ex=tour',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 const m=await p.evaluate(()=>{
   const c=document.getElementById('screen');
   const ctx=c.getContext('2d');
   const img=ctx.getImageData(0,0,c.width,c.height);
   let t=performance.now();
   for(let i=0;i<20;i++) ctx.putImageData(img,0,0);
   const put=(performance.now()-t)/20;
   const r=c.getBoundingClientRect();
   return {w:c.width,h:c.height,cssW:Math.round(r.width),cssH:Math.round(r.height),putMs:+put.toFixed(2),
     fps:document.getElementById('pg-fps').textContent.trim(),
     dpr:devicePixelRatio, workers: performance.now()>0};
 });
 console.log(JSON.stringify(m));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
