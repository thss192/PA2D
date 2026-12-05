const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage(); await p.setViewport({width:390,height:844,isMobile:true,hasTouch:true});
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(3000);
 const pc=()=>p.evaluate(()=>{const c=document.getElementById('hero-canvas');const d=c.getContext('2d').getImageData(0,540,c.width,1).data;let s=0,n=0;for(let x=0;x<c.width;x++){const i=x*4;if(d[i]<150&&d[i+1]>180&&d[i+2]>200){s+=x;n++;}}return n?Math.round(s/n):-1;});
 const x0=await pc();
 await p.tap('.touch[data-key="39"]'); // tap = down+up quickly
 await sleep(200);
 const x1=await pc();
 // press and hold via pointer events
 await p.evaluate(()=>{const btn=document.querySelector('.touch[data-key="39"]');btn.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}));});
 await sleep(700);
 await p.evaluate(()=>{const btn=document.querySelector('.touch[data-key="39"]');btn.dispatchEvent(new PointerEvent('pointerup',{bubbles:true}));});
 await sleep(150);
 const x2=await pc();
 console.log(JSON.stringify({tap:{x0,x1,moved:x1-x0},hold:{x1,x2,moved:x2-x1}}));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
