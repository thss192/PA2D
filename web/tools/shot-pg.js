const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.setViewport({width:1440,height:1000,deviceScaleFactor:1});
 await p.goto('https://prismarch.cn/new/playground/?ex=tour',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(4000);
 await p.screenshot({path:'preview-playground.png'});
 await b.close();
 console.log('shot ok');
})().catch(e=>{console.error(e);process.exit(1)});
