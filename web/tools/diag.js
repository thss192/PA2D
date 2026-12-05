const puppeteer=require('puppeteer-core');
(async()=>{
 const b=await puppeteer.launch({executablePath:'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',headless:'new',args:['--no-sandbox','--disable-gpu']});
 const p=await b.newPage();
 p.on('console',m=>console.log('CONSOLE',m.type(),m.text()));
 p.on('pageerror',e=>console.log('PAGEERROR',e.message));
 p.on('response',r=>{ if(r.status()>=400) console.log('HTTP',r.status(),r.url()); });
 p.on('requestfailed',r=>console.log('REQFAIL',r.url(),r.failure()&&r.failure().errorText));
 await p.goto('http://127.0.0.1:8099/wasm/runtime/index.html',{waitUntil:'load'});
 await new Promise(r=>setTimeout(r,5000));
 const st=await p.evaluate(()=>({s:document.getElementById('status').textContent,l:document.getElementById('log').textContent}));
 console.log('STATE',JSON.stringify(st));
 await b.close();
})();
