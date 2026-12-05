const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 const out={};
 for (const name of ['canvas_api','shape_api','window_api']) {
  await p.goto('https://prismarch.cn/page/'+name+'.html',{waitUntil:'load',ignoreHTTPSErrors:true});
  out[name]=await p.evaluate(()=>{
   const bodyKids=[...document.body.children].map(e=>e.tagName+'.'+(e.className||'').toString().slice(0,40));
   const main=document.querySelector('main,#content,.api-content,.content,.container');
   const sel=(el)=>el?{tag:el.tagName,cls:el.className,len:el.innerHTML.length,kids:el.children.length}:null;
   const counts={};
   for(const t of ['h1','h2','h3','h4','pre','table','img','code','ul','ol','p']) counts[t]=document.querySelectorAll(t).length;
   const imgs=[...document.querySelectorAll('img')].map(i=>i.getAttribute('src')).slice(0,10);
   const links=[...new Set([...document.querySelectorAll('a[href]')].map(a=>a.getAttribute('href')))].slice(0,40);
   return {bodyKids,counts,imgs,links,main:sel(main),mainKids:main?[...main.children].slice(0,15).map(e=>e.tagName+'.'+(e.className||'')+':'+(e.id||'')):null};
  });
 }
 console.log(JSON.stringify(out,null,2).slice(0,6000));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
