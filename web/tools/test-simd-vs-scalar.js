const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 1440, height: 1100 });
  await p.goto('https://prismarch.cn/new/docs/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(1500);

  const res = await p.evaluate(async () => {
    const mod = await import('/new/assets/runtime/main.js');
    const run = async (label, js, wasm) => {
      const c = document.createElement('canvas');
      c.width = 800; c.height = 600;
      c.style.cssText = 'position:fixed;left:-2000px;top:0';
      document.body.appendChild(c);
      const fps = [];
      const t0 = performance.now();
      const h = await mod.startPlayground({
        canvas: c, status: null, jsUrl: js, wasmUrl: wasm, assets: [],
        onLog: () => {}, onFps: (f) => fps.push(f),
      });
      await new Promise((r) => setTimeout(r, 3500));
      h.stop();
      c.remove();
      return { label, fps: fps.slice(-3), ms: Math.round(performance.now() - t0) };
    };
    return [
      await run('simd', '/new/assets/build/game.js', '/new/assets/build/game.wasm'),
      await run('scalar', '/new/assets/build/game-scalar.js', '/new/assets/build/game-scalar.wasm'),
    ];
  });
  console.log(JSON.stringify(res, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });