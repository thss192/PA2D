const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu','--ignore-certificate-errors']});
 const p=await b.newPage();
 const errs=[]; p.on('pageerror',e=>errs.push(e.message));
 const share='https://prismarch.cn/new/playground/#code=I2luY2x1ZGUgPHBhMmQuaD4KaW50IG1haW4oKXsgcmV0dXJuIDA7IH0K';
 await p.goto(share,{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(2500);
 const a=await p.evaluate(()=>({code:document.getElementById('editor').value,status:document.getElementById('pg-status').textContent,gutter:document.getElementById('gutter-inner').textContent.trimEnd().split('\n').length}));
 // scroll sync check
 await p.evaluate(()=>{const ed=document.getElementById('editor'); ed.value=Array.from({length:80},(_,i)=>'// '+i).join('\n'); ed.dispatchEvent(new Event('input',{bubbles:true})); ed.scrollTop=200;});
 await sleep(400);
 const sc=await p.evaluate(()=>({t:document.getElementById('gutter-inner').style.transform, st:document.getElementById('editor').scrollTop}));
 // hash change in same tab
 await p.evaluate(()=>{location.hash='code=Ly8gaGVsbG8gZnJvbSBoYXNo';});
 await sleep(500);
 const hc=await p.evaluate(()=>document.getElementById('editor').value);
 console.log(JSON.stringify({a,sc,hc,errs},null,2));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
