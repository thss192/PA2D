const puppeteer=require('puppeteer-core');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const flagSets={default:[],swift:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']};
(async()=>{
 for (const [name,extra] of Object.entries(flagSets)){
  const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors',...extra]});
  for (const [label,url,sel] of [['home','https://prismarch.cn/new/','hero-fps'],['pg-game','https://prismarch.cn/new/playground/?ex=game','pg-fps'],['pg-tour','https://prismarch.cn/new/playground/?ex=tour','pg-fps']]) {
    const p=await b.newPage(); await p.setViewport({width:1440,height:1100});
    await p.goto(url,{waitUntil:'load',ignoreHTTPSErrors:true});
    await sleep(5000);
    const s=[];
    for(let i=0;i<3;i++){ await sleep(1000); s.push(await p.evaluate(id=>document.getElementById(id).textContent.trim(),sel)); }
    console.log(name,label,JSON.stringify(s));
    await p.close();
  }
  await b.close();
 }
})().catch(e=>{console.error(e);process.exit(1)});
