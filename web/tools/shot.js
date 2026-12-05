const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu','--ignore-certificate-errors'],defaultViewport:{width:1440,height:900,deviceScaleFactor:1}});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(3000);
 await p.screenshot({path:'preview-landing.png'});
 await p.goto('https://prismarch.cn/new/playground/',{waitUntil:'load'});
 await sleep(3000);
 await p.screenshot({path:'preview-playground.png'});
 await b.close();
 console.log('shots done');
})().catch(e=>{console.error(e);process.exit(1)});
