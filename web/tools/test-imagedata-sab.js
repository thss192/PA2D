const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--ignore-certificate-errors','--enable-features=SharedArrayBuffer']});
 const p=await b.newPage();
 await p.goto('https://prismarch.cn/new/docs/',{waitUntil:'load',ignoreHTTPSErrors:true});
 const r=await p.evaluate(()=>{
   const out={};
   try{
     const sab=new SharedArrayBuffer(800*600*4);
     const view=new Uint8ClampedArray(sab);
     const t0=performance.now();
     let img;
     for(let i=0;i<30;i++) img=new ImageData(view,800,600);
     out.imageDataSAB='ok'; out.ctorMs=+((performance.now()-t0)/30).toFixed(3);
     const c=document.createElement('canvas'); c.width=800;c.height=600;
     const ctx=c.getContext('2d',{alpha:false});
     const t1=performance.now();
     for(let i=0;i<30;i++) ctx.putImageData(img,0,0);
     out.putMs=+((performance.now()-t1)/30).toFixed(3);
   }catch(e){ out.imageDataSAB='ERR '+e.message; }
   // ¶Ô±È£ºÆÕÍ¨ array + set ¿½±´
   try{
     const buf=new Uint8ClampedArray(800*600*4);
     const t=performance.now();
     for(let i=0;i<30;i++) buf.set(buf);
     out.copyMs=+((performance.now()-t)/30).toFixed(3);
   }catch(e){}
   return out;
 });
 console.log(JSON.stringify(r));
 await b.close();
})().catch(e=>{console.error(e);process.exit(1)});
