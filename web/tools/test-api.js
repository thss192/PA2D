const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 const out={};
 for (const [slug,expect] of [['canvas',{h2:5,table:16,code:5}],['shape',{h2:4,table:14,code:1}],['window',{h2:5,table:19,code:6}]]) {
   await p.goto('https://prismarch.cn/new/docs/api/'+slug+'.html',{waitUntil:'load',ignoreHTTPSErrors:true});
   await sleep(500);
   out[slug]=await p.evaluate(()=>{
     const q=s=>document.querySelectorAll(s).length;
     const toc=[...document.querySelectorAll('.api-toc a[href^="#"]')].map(a=>a.getAttribute('href'));
     const broken=toc.filter(h=>!document.getElementById(h.slice(1)));
     const firstH2=document.querySelector('.api-body h2');
     const code=document.querySelector('.code code');
     const side=document.querySelector('.api-side-box').getBoundingClientRect();
     return {h2:q('.api-body h2'),h3:q('.api-body h3'),table:q('.api-table'),code:q('.code'),
       toc:toc.length,broken,leftmost:document.body.scrollWidth>window.innerWidth,
       h2Text:firstH2?firstH2.textContent.trim():'',codeChars:code?code.textContent.length:0,
       sidebarRight:Math.round(side.right), bodyFont:getComputedStyle(document.querySelector('.api-body p')).fontSize,
       title:document.title};
   });
   out[slug].expected=expect;
 }
 // copy button
 await p.click('.code .copy');
 await sleep(300);
 out.copy=await p.evaluate(()=>{const b=document.querySelector('.code .copy');return {text:b.textContent,done:b.classList.contains('done')}});
 // index page
 await p.goto('https://prismarch.cn/new/docs/api/',{waitUntil:'load',ignoreHTTPSErrors:true});
 out.index=await p.evaluate(()=>({cards:document.querySelectorAll('.api-card').length,links:[...document.querySelectorAll('.api-card')].map(a=>a.getAttribute('href'))}));
 // docs links now internal
 await p.goto('https://prismarch.cn/new/docs/',{waitUntil:'load',ignoreHTTPSErrors:true});
 out.docsLinks=await p.evaluate(()=>[...document.querySelectorAll('a[href*="api/"]')].map(a=>a.getAttribute('href')));
 console.log(JSON.stringify({out,errs},null,1));
 await p.goto('https://prismarch.cn/new/docs/api/canvas.html',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(400);
 await p.screenshot({path:'preview-api.png'});
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
