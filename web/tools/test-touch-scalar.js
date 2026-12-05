const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setUserAgent('Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/119.0 Mobile Safari/537.36');
  await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  await p.goto('https://prismarch.cn/new/playground/?ex=game&nosimd=1', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(5000);

  // 挡板中心：扫描 y=540 一行，取非背景像素的中心
  const paddleX = () => p.evaluate(() => {
    const c = document.getElementById('screen');
    const row = c.getContext('2d').getImageData(0, 540, c.width, 1).data;
    let sum = 0, n = 0;
    for (let x = 0; x < c.width; x++) {
      const i = x * 4;
      if (row[i] + row[i + 1] + row[i + 2] > 150) { sum += x; n++; }
    }
    return n ? Math.round(sum / n) : -1;
  });

  const x0 = await paddleX();
  const box = await (await p.$('#pg-touch button[data-key="39"]')).boundingBox();
  await p.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await p.mouse.down();
  await sleep(160);
  await p.mouse.up();
  await sleep(400);
  const x1 = await paddleX();

  // 长按 500ms 应移动更多
  await p.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await p.mouse.down();
  await sleep(500);
  await p.mouse.up();
  await sleep(400);
  const x2 = await paddleX();

  // 运行服务端标量编译产物
  const build = await p.evaluate(async () => {
    const code = `#include <pa2d.h>\nusing namespace pa2d;\nint main(){Window w(320,200,"s");Canvas c(320,200,0xFF101010);w.show();while(!w.isClosed()){c.clear(0xFF101010);c.circle(160,100,50,0xFF22D3EE_fill);w.render(c);}return 0;}`;
    const r = await fetch('/new/api/compile', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ code, simd: false }) });
    return r.json();
  });
  const runScalarBuild = await p.evaluate(async (b) => {
    const mod = await import('/new/assets/runtime/main.js');
    const c = document.createElement('canvas');
    c.width = 320; c.height = 200;
    c.style.cssText = 'position:fixed;left:-1000px;top:0';
    document.body.appendChild(c);
    const fps = [];
    const h = await mod.startPlayground({ canvas: c, status: null, jsUrl: b.js, wasmUrl: b.wasm, assets: [], onLog: () => {}, onFps: (f) => fps.push(f) });
    await new Promise((r) => setTimeout(r, 2500));
    h.stop();
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let cyan = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] < 120 && d[i + 1] > 150 && d[i + 2] > 180) cyan++;
    return { fps: fps.slice(-2), cyan };
  }, build);

  console.log(JSON.stringify({ touch: { x0, x1, tap: x1 - x0, longPress: x2 - x1 }, build, runScalarBuild, errs }, null, 1));
  await p.screenshot({ path: 'preview-mobile-game.png' });
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });