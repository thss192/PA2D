const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const res={};
 for (const vp of [{w:1440,h:1100,n:'desk'},{w:390,h:844,n:'phone'}]) {
   const p=await b.newPage(); await p.setViewport({width:vp.w,height:vp.h,isMobile:vp.n==='phone',hasTouch:vp.n==='phone'});
   await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
   await sleep(3000);
   res[vp.n]=await p.evaluate(()=>{
     const c=document.getElementById('hero-canvas');
     const r=c.getBoundingClientRect();
     const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
     const colors=new Set(); let lit=0;
     for(let i=0;i<d.length;i+=4){ if(d[i]+d[i+1]+d[i+2]>40) lit++; if(colors.size<400) colors.add((d[i]<<16)|(d[i+1]<<8)|d[i+2]); }
     return {overflow:document.scrollingElement.scrollWidth>innerWidth+1,
       canvasBox:{w:Math.round(r.width),h:Math.round(r.height)}, lit, colors:colors.size,
       tabs:[...document.querySelectorAll('.lab-tab')].map(t=>t.textContent.trim()),
       status:document.getElementById('hero-status').textContent.trim(),
       touchVisible:!document.querySelector('.touch').hidden,
       footVisible:!!document.querySelector('.stage-foot').getBoundingClientRect().height};
   });
   await p.screenshot({path:'preview-hero-'+vp.n+'.png'});
   await p.close();
 }
 console.log(JSON.stringify(res,null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
