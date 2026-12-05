const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:390,height:760});
 await p.goto('https://prismarch.cn/page/canvas_api.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(()=>{
  const bn=document.getElementById('pa2d-migrate-banner').getBoundingClientRect();
  const f=document.querySelector('.api-footer').getBoundingClientRect();
  return {pad:getComputedStyle(document.body).paddingBottom,bannerH:Math.round(bn.height),bannerTop:Math.round(bn.top),footerBottom:Math.round(f.bottom),covered:f.bottom>bn.top};
 });
 console.log(JSON.stringify(r));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
