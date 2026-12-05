const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 const out={};
 await p.goto('https://prismarch.cn/new/examples/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(800);
 out.examples=await p.evaluate(()=>({cards:document.querySelectorAll('.ex').length,
   first:document.querySelector('.ex h3').textContent.trim(),
   links:[...document.querySelectorAll('.ex:first-child .ex-actions a')].map(a=>a.getAttribute('href')),
   img:getComputedStyle(document.querySelector('.p5')).backgroundImage.includes('game.png')}));
 await p.goto('https://prismarch.cn/new/playground/?ex=game',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(4000);
 out.pg=await p.evaluate(()=>{
   const c=document.getElementById('screen');
   const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
   let lit=0; for(let i=0;i<d.length;i+=4) if(d[i]+d[i+1]+d[i+2]>40) lit++;
   return {opts:[...document.querySelectorAll('#examples option')].map(o=>o.textContent.trim()),
     selected:document.getElementById('examples').selectedIndex,
     lines:document.getElementById('editor').value.split('\n').length,
     status:document.getElementById('pg-status').textContent.trim(), lit};
 });
 console.log(JSON.stringify({out,errs},null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
