const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const out = {};

  // 1) playground 强制标量
  const p = await b.newPage();
  await p.setUserAgent('Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/119.0 Mobile Safari/537.36');
  await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
  await p.goto('https://prismarch.cn/new/playground/?ex=game&nosimd=1', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(6000);
  out.playgroundScalar = await p.evaluate(() => {
    const c = document.getElementById('screen');
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let lit = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
    return {
      status: document.getElementById('pg-status').textContent.trim(),
      fps: document.getElementById('pg-fps').textContent.trim(),
      lit,
      wasm: document.querySelector('script') ? 'n/a' : 'n/a',
    };
  });

  // 2) 触摸按钮：点“→”后挡板应右移
  const paddleX = () => p.evaluate(() => {
    const c = document.getElementById('screen');
    const d = c.getContext('2d').getImageData(0, 560, c.width, 30).data;
    let sum = 0, n = 0;
    for (let x = 0; x < c.width; x++) {
      const i = (10 * c.width + x) * 4;
      if (d[i] > 180 && d[i + 1] > 180 && d[i + 2] > 180) { sum += x; n++; }
    }
    return n ? Math.round(sum / n) : -1;
  });
  const x0 = await paddleX();
  const btn = await p.$('#pg-touch button[data-key="39"]');
  const box = await btn.boundingBox();
  await p.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await p.mouse.down();
  await sleep(500);
  await p.mouse.up();
  await sleep(150);
  const x1 = await paddleX();
  out.touch = { x0, x1, moved: x1 - x0, visible: await p.evaluate(() => getComputedStyle(document.getElementById('pg-touch')).display) };

  // 3) 服务端标量编译
  out.compileScalar = await p.evaluate(async () => {
    const code = `#include <pa2d.h>\nusing namespace pa2d;\nint main(){Window w(320,200,"s");Canvas c(320,200,0xFF101010);w.show();while(!w.isClosed()){c.clear(0xFF101010);c.circle(160,100,50,0xFF22D3EE_fill);w.render(c);}return 0;}`;
    const r = await fetch('/new/api/compile', {
      method: 'POST', headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ code, simd: false }),
    });
    const d = await r.json();
    return { ok: r.ok, js: d.js, wasm: d.wasm, ms: d.ms };
  });

  await p.screenshot({ path: 'preview-mobile-scalar.png' });
  out.errs = errs;

  // 4) hero 强制标量
  const h = await b.newPage();
  await h.setViewport({ width: 1280, height: 900 });
  const herrs = [];
  h.on('pageerror', (e) => herrs.push(e.message));
  await h.goto('https://prismarch.cn/new/?nosimd=1', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(5000);
  out.heroScalar = await h.evaluate(() => ({
    status: document.getElementById('hero-status').textContent.trim(),
    fps: document.getElementById('hero-fps').textContent.trim(),
  }));
  out.heroErrs = herrs;

  console.log(JSON.stringify(out, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });