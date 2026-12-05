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
  p.on('pageerror', (e) => errs.push('pageerror: ' + e.message));
  p.on('console', (m) => { if (m.type() === 'error') errs.push('console: ' + m.text()); });

  await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(9000);

  const state = await p.evaluate(() => {
    const c = document.getElementById('screen');
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let lit = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
    return {
      status: document.getElementById('pg-status').textContent.trim(),
      fps: document.getElementById('pg-fps').textContent.trim(),
      lit,
      log: document.getElementById('pg-log').textContent.trim().slice(0, 300),
      mode: document.querySelector('.sab-help') ? 'fallback' : 'running',
    };
  });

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
  const btn = await p.$('#pg-touch button[data-key="39"]');
  const box = btn ? await btn.boundingBox() : null;
  if (box) {
    await p.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
    await p.mouse.down();
    await sleep(160);
    await p.mouse.up();
    await sleep(600);
  }
  const x1 = await paddleX();

  await p.screenshot({ path: 'preview-legacy.png' });
  console.log(JSON.stringify({ state, touch: { x0, x1, moved: x1 - x0, box: !!box }, errs: errs.slice(0, 6) }, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });