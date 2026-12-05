const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message));
 const pages={};
 for (const u of ['/new/','/new/docs/','/new/examples/','/new/playground/','/new/docs/api/canvas.html']) {
  await p.goto('https://prismarch.cn'+u,{waitUntil:'load',ignoreHTTPSErrors:true});
  await sleep(400);
  pages[u]=await p.evaluate(()=>{const n=[...document.querySelectorAll('.nav-links a')].map(a=>a.textContent.trim()); const dup=n.filter((x,i)=>n.indexOf(x)!==i); return {nav:n,dup};});
 }
 const dl=await (async()=>{
  await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
  const href=await p.evaluate(()=>document.querySelector('a.btn-dl[download]').getAttribute('href'));
  const res=await p.evaluate(async (h)=>{const r=await fetch(h);return {status:r.status,type:r.headers.get('content-type'),len:(await r.arrayBuffer()).byteLength};}, href);
  return {href,res};
 })();
 console.log(JSON.stringify({pages,dl,errs},null,1).slice(0,2200));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
