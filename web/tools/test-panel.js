const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 await p.goto('https://prismarch.cn/new/playground/?ex=game',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 // produce one chat exchange so the panel screenshot has content
 await p.type('#ai-input','给这个打砖块游戏加一个分数上限提示');
 await p.keyboard.press('Enter');
 for(let i=0;i<60;i++){ await sleep(800); if(!(await p.evaluate(()=>document.getElementById('ai-send').disabled))) break; }
 const layout=await p.evaluate(()=>{
   const log=document.getElementById('ai-log');
   return {messages:log.querySelectorAll('.ai-msg').length, logH:Math.round(log.getBoundingClientRect().height),
     scrollable:log.scrollHeight>log.clientHeight, overflow:document.scrollingElement.scrollWidth>innerWidth+1,
     fps:document.getElementById('pg-fps').textContent.trim(), meta:document.getElementById('ai-meta').textContent.trim(),
     banner:document.getElementById('check-banner').hidden};
 });
 await p.screenshot({path:'preview-ai-panel.png'});
 console.log(JSON.stringify({layout,errs}));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
