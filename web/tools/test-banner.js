const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:900});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message));
 const out={};
 for (const n of ['canvas_api','shape_api','window_api']) {
   await p.goto('https://prismarch.cn/page/'+n+'.html',{waitUntil:'load',ignoreHTTPSErrors:true});
   await sleep(600);
   out[n]=await p.evaluate(()=>{
     const bn=document.getElementById('pa2d-migrate-banner');
     const nav=document.querySelector('.api-navbar');
     const r=bn.getBoundingClientRect(), nr=nav.getBoundingClientRect();
     return {banner:!!bn, bottom:Math.round(r.bottom), h:Math.round(r.height),
       overlap:!(r.top>=nr.bottom||r.bottom<=nr.top),
       link:bn.querySelector('a').getAttribute('href'),
       vw:innerWidth, textFits:bn.scrollWidth<=bn.clientWidth+1};
   });
 }
 await p.setViewport({width:390,height:760});
 await p.goto('https://prismarch.cn/page/canvas_api.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(600);
 out.mobile=await p.evaluate(()=>{const bn=document.getElementById('pa2d-migrate-banner');const r=bn.getBoundingClientRect();return {h:Math.round(r.height),textFits:bn.scrollWidth<=bn.clientWidth+1,navOverlap:r.top>0}});
 console.log(JSON.stringify({out,errs},null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
