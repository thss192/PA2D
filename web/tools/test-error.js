const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu','--ignore-certificate-errors']});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/new/playground/?ex=tour',{waitUntil:'load',ignoreHTTPSErrors:true});
 await sleep(3000);
 await p.evaluate(()=>{const ed=document.getElementById('editor'); ed.value='#include <pa2d.h>\nint main() { this_is_not_cpp; }'; ed.dispatchEvent(new Event('input',{bubbles:true}));});
 await p.click('#run');
 for(let i=0;i<20;i++){await sleep(1000); const s=await p.evaluate(()=>document.getElementById('pg-status').textContent); if(s.includes('Ê§°Ü')) break;}
 const out=await p.evaluate(()=>({status:document.getElementById('pg-status').textContent, log:document.getElementById('pg-log').textContent.slice(0,400)}));
 console.log(JSON.stringify(out,null,2));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
