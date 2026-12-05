const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
 const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
 const out={};
 await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
 const hero=[];
 for(let i=0;i<3;i++){ await sleep(1200); hero.push(await p.evaluate(()=>document.getElementById('hero-fps').textContent.trim())); }
 out.hero=hero;
 await p.goto('https://prismarch.cn/new/playground/',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(5000);
 const pg=[];
 for(let i=0;i<3;i++){ await sleep(1200); pg.push(await p.evaluate(()=>document.getElementById('pg-fps').textContent.trim())); }
 out.pg=pg;
 // break code to show banner, then screenshot
 await p.evaluate(()=>{const ed=document.getElementById('editor');ed.value=ed.value.replace('win.render(canvas);','win.render(canvas)');ed.dispatchEvent(new Event('input',{bubbles:true}));});
 for(let i=0;i<20;i++){ await sleep(800); const st=await p.evaluate(()=>document.getElementById('check-banner').dataset.state); if(st==='err') break; }
 out.banner=await p.evaluate(()=>({text:document.getElementById('check-text').textContent.trim(),state:document.getElementById('check-banner').dataset.state}));
 out.meta=await p.evaluate(()=>document.getElementById('ai-meta').textContent.trim());
 out.chatCount=await p.evaluate(()=>document.querySelectorAll('#ai-log .ai-msg').length);
 await p.screenshot({path:'preview-ai-check.png'});
 console.log(JSON.stringify(out,null,1));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
