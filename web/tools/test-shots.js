const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 const fails=[];
 p.on('response',r=>{const u=r.url(); if(/shots\//.test(u)) fails.push(r.status()+' '+u.split('/').pop());});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await p.evaluate(()=>document.getElementById('shots').scrollIntoView());
 await sleep(2500);
 const r=await p.evaluate(()=>[...document.querySelectorAll('.shot img')].map(i=>({src:i.getAttribute('src').split('/').pop(),w:i.naturalWidth,h:i.naturalHeight,complete:i.complete})));
 await p.screenshot({path:'preview-home-shots.png'});
 console.log(JSON.stringify({r,fails}));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
