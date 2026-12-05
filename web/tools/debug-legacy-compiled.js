const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 900, height: 800 });
  await p.evaluateOnNewDocument(() => {
    Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
  });
  p.on('console', (m) => console.log('[page]', m.type(), m.text().slice(0, 200)));
  p.on('pageerror', (e) => console.log('[err]', e.message));
  await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(2500);

  const out = await p.evaluate(async () => {
    const mod = await import('/new/assets/runtime/main.js');
    const c = document.createElement('canvas');
    c.width = 320; c.height = 200;
    c.style.cssText = 'position:fixed;left:0;top:0;z-index:9999';
    document.body.appendChild(c);
    const logs = [];
    const fps = [];
    let h;
    try {
      h = await mod.startLegacy({
        canvas: c, status: null,
        jsUrl: '/new/api/build/b32c3668ce56119b7b670369.js',
        wasmUrl: '/new/api/build/b32c3668ce56119b7b670369.wasm',
        assets: [],
        onLog: (k, t) => logs.push(k + ': ' + t),
        onFps: (f) => fps.push(f),
      });
    } catch (e) {
      return { error: String(e) };
    }
    await new Promise((r) => setTimeout(r, 4000));
    const msgs = [];
    h.worker.addEventListener('message', (e) => msgs.push(e.data.type + (e.data.text ? ':' + e.data.text : '')));
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let cyan = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] < 120 && d[i + 1] > 150 && d[i + 2] > 180) cyan++;
    h.stop();
    return { fps: fps.slice(-3), cyan, logs: logs.slice(0, 8), msgs: msgs.slice(0, 8) };
  });
  console.log(JSON.stringify(out, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });