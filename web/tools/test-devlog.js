const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 const out={};
 await p.goto('https://prismarch.cn/new/devlog/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(400);
 out.devlog=await p.evaluate(()=>({h1:document.querySelector('h1').textContent.trim(),
   h2:document.querySelector('.log-head h2').textContent.trim(),
   roadmap:document.querySelectorAll('.roadmap div').length,
   foot:[...document.querySelectorAll('.foot-links a')].map(a=>a.textContent.trim()),
   overflow:document.body.scrollWidth>innerWidth+1}));
 await p.screenshot({path:'preview-devlog.png'});
 // footers on other pages
 out.footers={};
 for (const u of ['/new/','/new/docs/','/new/examples/','/new/playground/','/new/docs/api/canvas.html']) {
   await p.goto('https://prismarch.cn'+u,{waitUntil:'load',ignoreHTTPSErrors:true});
   out.footers[u]=await p.evaluate(()=>[...document.querySelectorAll('.foot-links a')].map(a=>a.getAttribute('href')));
 }
 // AI panel disabled state
 await p.goto('https://prismarch.cn/new/playground/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(1500);
 out.ai=await p.evaluate(()=>({input:document.getElementById('ai-input').disabled, btn:document.getElementById('ai-input').nextElementSibling.disabled, msg:document.getElementById('ai-msg').textContent.trim().slice(0,60), hint:document.querySelector('.ai-head .hint').textContent.trim()}));
 // legacy devlog banner
 await p.goto('https://prismarch.cn/devLogs.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 out.legacy=await p.evaluate(()=>{const bn=document.getElementById('pa2d-migrate-banner');return {banner:!!bn, link:bn?bn.querySelector('a').getAttribute('href'):null, h:bn?Math.round(bn.getBoundingClientRect().height):0};});
 console.log(JSON.stringify({out,errs},null,1).slice(0,2400));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
