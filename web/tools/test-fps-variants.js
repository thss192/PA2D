const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const variants=[
 {n:'default',args:[]},
 {n:'gpu',args:['--enable-gpu','--use-angle=d3d11','--ignore-gpu-blocklist','--enable-gpu-rasterization']},
 {n:'swiftshader',args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']},
];
(async()=>{
 for (const v of variants){
  let b;
  try{
   b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors',...v.args]});
   const p=await b.newPage(); await p.setViewport({width:1440,height:1000});
   await p.goto('https://prismarch.cn/new/',{waitUntil:'load',ignoreHTTPSErrors:true});
   await sleep(4000);
   const s=[];
   for(let i=0;i<3;i++){ s.push(await p.evaluate(()=>document.getElementById('hero-fps').textContent.trim())); await sleep(1200); }
   console.log(v.n, JSON.stringify(s));
  }catch(e){ console.log(v.n,'ERR',e.message.slice(0,80)); }
  finally{ if(b) await b.close(); }
 }
})().catch(e=>{console.error(e);process.exit(1)});
