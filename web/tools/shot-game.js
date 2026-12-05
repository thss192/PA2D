const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors','--force-device-scale-factor=1']});
 const p=await b.newPage(); await p.setViewport({width:1280,height:1000,deviceScaleFactor:1});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(2500);
 await p.click('#hero-canvas'); await p.keyboard.press('Space'); await sleep(1800);
 const el=await p.$('#hero-canvas');
 await el.screenshot({path:'site/assets/shots/game.png'});
 console.log('shot saved');
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
