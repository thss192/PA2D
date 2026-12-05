const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:900});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message));
 await p.goto('https://prismarch.cn/page/canvas_api.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(1200);
 const r=await p.evaluate(()=>{
   const bn=document.getElementById('pa2d-migrate-banner');
   const link=bn?bn.querySelector('a').getAttribute('href'):null;
   const nav=document.querySelector('.api-navbar')||document.querySelector('nav');
   return {banner:!!bn, link, tables:document.querySelectorAll('table').length,
     title:document.title, navTop:nav?Math.round(nav.getBoundingClientRect().top):null,
     bannerH:bn?Math.round(bn.getBoundingClientRect().height):0,
     firstH2:(document.querySelector('h2')||{}).textContent};
 });
 console.log(JSON.stringify({r,errs},null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
