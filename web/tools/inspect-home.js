const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(()=>{
  const secs=[...document.querySelectorAll('section, .section')].map(s=>({id:s.id,cls:(s.className||'').toString().slice(0,40),h:(s.querySelector('h1,h2,h3')||{}).textContent?.trim().slice(0,40)})).filter(x=>x.h);
  const dl=[...document.querySelectorAll('a[href]')].map(a=>a.getAttribute('href')).filter(h=>/\.(exe|zip|h|7z|pdf)$/i.test(h)||/download|videos\//i.test(h));
  const imgs=[...document.querySelectorAll('img')].map(i=>i.getAttribute('src')).filter(Boolean).slice(0,12);
  return {title:document.title, secs, dl:[...new Set(dl)], imgs};
 });
 console.log(JSON.stringify(r,null,1).slice(0,3000));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
