const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setUserAgent('Mozilla/5.0 (Linux; Android 10) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/86.0 Mobile Safari/537.36');
  await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  await p.evaluateOnNewDocument(() => {
    Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
  });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(3000);

  const res = await p.evaluate(async () => {
    const code = `#include <pa2d.h>\nusing namespace pa2d;\nint main(){Window w(320,200,"legacy");Canvas c(320,200,0xFF101010);w.show();int n=0;while(!w.isClosed()&&n<100000){c.clear(0xFF101010);c.circle(160,100,60,0xFF22D3EE_fill);c.text(20,30,"legacy ok",18,0xFFFFFFFF);w.render(c);n++;}return 0;}`;
    const r = await fetch('/new/api/compile', {
      method: 'POST', headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ code, mode: 'legacy' }),
    });
    const d = await r.json();
    const txt = r.ok ? await (await fetch(d.js)).text() : '';
    return { ok: r.ok, status: r.status, js: d.js, wasm: d.wasm, ms: d.ms, error: d.error, log: (d.log || '').slice(-2500), asyncify: txt.includes('Asyncify') };
  });

  let run = null;
  if (res.ok) {
    run = await p.evaluate(async (b) => {
      const mod = await import('/new/assets/runtime/main.js');
      const c = document.createElement('canvas');
      c.width = 320; c.height = 200;
      c.style.cssText = 'position:fixed;left:-2000px;top:0';
      document.body.appendChild(c);
      const fps = [];
      const h = await mod.startLegacy({
        canvas: c, status: null, jsUrl: b.js, wasmUrl: b.wasm, assets: [],
        onLog: () => {}, onFps: (f) => fps.push(f),
      });
      await new Promise((r) => setTimeout(r, 4000));
      h.stop();
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      let cyan = 0, white = 0;
      for (let i = 0; i < d.length; i += 4) {
        if (d[i] < 120 && d[i + 1] > 150 && d[i + 2] > 180) cyan++;
        if (d[i] > 200 && d[i + 1] > 200 && d[i + 2] > 200) white++;
      }
      return { fps: fps.slice(-2), cyan, white };
    }, res);
  }

  console.log(JSON.stringify({ compile: res, run, errs: errs.slice(0, 4) }, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });