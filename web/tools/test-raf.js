const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 const raf=await p.evaluate(async()=>{let n=0;const t0=performance.now();await new Promise(res=>{function f(){n++;if(performance.now()-t0<2000)requestAnimationFrame(f);else res();}requestAnimationFrame(f);});return Math.round(n*1000/(performance.now()-t0));});
 console.log('rAF fps on hero page:', raf);
 await sleep(1500);
 console.log('hero fps label:', await p.evaluate(()=>document.getElementById('hero-fps').textContent.trim()));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
