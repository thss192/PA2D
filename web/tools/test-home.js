const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(3500);
 const r=await p.evaluate(()=>{
   const shots=[...document.querySelectorAll('.shot img')].map(i=>({src:i.getAttribute('src').split('/').pop(),w:i.naturalWidth,h:i.naturalHeight}));
   const dl=[...document.querySelectorAll('.btn-dl')].map(a=>({t:a.textContent.trim(),h:a.getAttribute('href')}));
   const nav=[...document.querySelectorAll('.nav-links a')].map(a=>a.textContent.trim());
   const hero=(()=>{const c=document.getElementById('hero-canvas');const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>40)n++;return n})();
   return {shots,dl,nav,hero,overflow:document.body.scrollWidth>innerWidth+1,
     sections:[...document.querySelectorAll('section')].map(s=>s.id||s.querySelector('h2')?.textContent.trim()).filter(Boolean)};
 });
 await p.evaluate(()=>document.getElementById('download').scrollIntoView());
 await sleep(600);
 await p.screenshot({path:'preview-home-download.png'});
 console.log(JSON.stringify({r,errs},null,1).slice(0,2500));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
