const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:390,height:760});
 await p.goto('https://prismarch.cn/page/canvas_api.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 await p.evaluate(()=>window.scrollTo(0,document.body.scrollHeight));
 await sleep(500);
 const r=await p.evaluate(()=>{
  const bn=document.getElementById('pa2d-migrate-banner').getBoundingClientRect();
  const f=document.querySelector('.api-footer').getBoundingClientRect();
  return {bannerTop:Math.round(bn.top),footerBottom:Math.round(f.bottom),covered:f.bottom>bn.top+1};
 });
 console.log(JSON.stringify(r));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
