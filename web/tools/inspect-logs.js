const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/devLogs.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(()=>({
   title:document.title,
   h1:(document.querySelector('h1')||{}).textContent,
   h2:[...document.querySelectorAll('h2')].slice(0,10).map(e=>e.textContent.trim().slice(0,50)),
   h3:[...document.querySelectorAll('h3')].slice(0,10).map(e=>e.textContent.trim().slice(0,50)),
   articles:document.querySelectorAll('article,.log,.devlog,.timeline-item').length,
   bodyChars:document.body.innerText.length,
   sample:document.body.innerText.slice(0,600)
 }));
 console.log(JSON.stringify(r,null,1).slice(0,2500));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
