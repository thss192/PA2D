const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:900});
 await p.goto('https://prismarch.cn/page/canvas_api.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(()=>{
   const nav=document.querySelector('.api-navbar');
   const cs=getComputedStyle(nav);
   const bn=document.getElementById('pa2d-migrate-banner');
   return {pos:cs.position,top:cs.top,z:cs.zIndex,h:nav.getBoundingClientRect().height,
     navRect:nav.getBoundingClientRect().toJSON(),
     bannerRect:bn.getBoundingClientRect().toJSON(),
     bodyPad:getComputedStyle(document.body).paddingTop};
 });
 console.log(JSON.stringify(r,null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
