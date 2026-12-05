const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000,deviceScaleFactor:1});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(2500);
 await p.click('#hero-canvas'); await p.keyboard.press('Space');
 await sleep(1200);
 await p.screenshot({path:'preview-hero-lab.png'});
 await p.click('.lab-tab[data-view="code"]'); await sleep(500);
 await p.screenshot({path:'preview-hero-code.png'});
 console.log('shots ok');
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
