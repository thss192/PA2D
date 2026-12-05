const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu','--ignore-certificate-errors']});
 const p=await b.newPage();
 const errs=[]; p.on('pageerror',e=>errs.push(e.message)); p.on('console',m=>{if(m.type()==='error')errs.push(m.text())});
 await p.goto('https://prismarch.cn/new/examples/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(800);
 const cards=await p.evaluate(()=>document.querySelectorAll('.ex').length);
 const links=await p.evaluate(()=>[...document.querySelectorAll('.ex-actions a')].map(a=>a.getAttribute('href')));
 await p.goto('https://prismarch.cn/new/playground/?ex=image',{waitUntil:'load'});
 await sleep(4000);
 const st=await p.evaluate(()=>document.getElementById('pg-status').textContent);
 const stats=await p.evaluate(()=>{
   const c=document.getElementById('screen');
   const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
   const set=new Set(); let lit=0, red=0;
   for(let i=0;i<d.length;i+=4){
     const v=d[i]+d[i+1]+d[i+2];
     if(v>40){lit++; set.add(((d[i]>>4)<<8)|((d[i+1]>>4)<<4)|(d[i+2]>>4));}
     if(v>600 && d[i]>200 && d[i+1]<140) red++;   // the red failure text would be bright red
   }
   return {w:c.width,h:c.height,lit,colors:set.size,failureRed:red};
 });
 console.log(JSON.stringify({cards,links,st,stats,errs},null,2));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
