const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.setUserAgent('Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/119.0 Mobile Safari/537.36');
 await p.setViewport({width:412,height:915,isMobile:true,hasTouch:true,deviceScaleFactor:2});
 const errs=[];p.on('pageerror',e=>errs.push(e.message));
 await p.goto('https://prismarch.cn/new/playground/?ex=game&nosimd=1',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 const pg=await p.evaluate(()=>{
   const c=document.getElementById('screen'),t=document.getElementById('pg-touch');
   const cr=c.getBoundingClientRect(),tr=t.getBoundingClientRect();
   return {canvasTop:Math.round(cr.top),canvasH:Math.round(cr.height),touchTop:Math.round(tr.top),touchBottom:Math.round(tr.bottom),vh:innerHeight,status:document.getElementById('pg-status').textContent.trim(),fps:document.getElementById('pg-fps').textContent.trim(),scrollW:document.scrollingElement.scrollWidth};
 });
 await p.screenshot({path:'preview-mobile-fixed.png'});
 const h=await b.newPage();
 await h.setUserAgent('Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/119.0 Mobile Safari/537.36');
 await h.setViewport({width:412,height:915,isMobile:true,hasTouch:true,deviceScaleFactor:2});
 await h.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 const hero=await h.evaluate(()=>{const c=document.getElementById('hero-canvas');const r=c.getBoundingClientRect();return {top:Math.round(r.top),h:Math.round(r.height),vh:innerHeight,status:document.getElementById('hero-status').textContent.trim(),fps:document.getElementById('hero-fps').textContent.trim(),scrollW:document.scrollingElement.scrollWidth};});
 console.log(JSON.stringify({pg,hero,errs},null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
