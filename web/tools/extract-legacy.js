const puppeteer=require('puppeteer-core');
const fs=require('fs');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 fs.mkdirSync('tools/legacy',{recursive:true});
 const census={};
 for (const name of ['canvas_api','shape_api','window_api']) {
  await p.goto('https://prismarch.cn/page/'+name+'.html',{waitUntil:'load',ignoreHTTPSErrors:true});
  const data=await p.evaluate(()=>{
    const c=document.querySelector('.api-content-container');
    const html=c.innerHTML;
    const classes={};
    c.querySelectorAll('*').forEach(e=>{(e.className||'').toString().split(/\s+/).filter(Boolean).forEach(k=>classes[k]=(classes[k]||0)+1);});
    const ids=[...c.querySelectorAll('[id]')].map(e=>e.id);
    const eh=[...c.querySelectorAll('h2')].map(h=>({id:h.id,t:h.textContent.trim()}));
    const on=[...c.querySelectorAll('[onclick],[data-toggle]')].length;
    return {html,classes,ids,eh,on};
  });
  fs.writeFileSync('tools/legacy/'+name+'.content.html',data.html);
  census[name]={chars:data.html.length,classes:data.classes,ids:data.ids.length,h2:data.eh,interactive:data.on};
 }
 console.log(JSON.stringify(census,null,1).slice(0,5000));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
