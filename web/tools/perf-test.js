// Measures frame pacing and input round-trip in a real browser.
const puppeteer = require('puppeteer-core');
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const URL = 'http://127.0.0.1:8099/wasm/runtime/index.html';

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const browser = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--disable-gpu'],
  });
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(e.message));
  page.on('console', (m) => { if (m.type() === 'error') errors.push(m.text()); });
  await page.goto(URL, { waitUntil: 'load' });
  await sleep(2500);

  const seqOf = () => page.evaluate(() => Atomics.load(window.__pa2d.ctrl, 3));
  const a = await seqOf();
  await sleep(2000);
  const b = await seqOf();

  // input: move the mouse over the canvas, the demo draws a halo there
  const box = await page.evaluate(() => {
    const r = document.getElementById('screen').getBoundingClientRect();
    return { x: r.x, y: r.y, w: r.width, h: r.height };
  });
  await page.mouse.move(box.x + box.w * 0.25, box.y + box.h * 0.75);
  await sleep(400);
  const mouseState = await page.evaluate(() => ({
    mx: Atomics.load(window.__pa2d.ctrl, 13),
    my: Atomics.load(window.__pa2d.ctrl, 14),
    inside: Atomics.load(window.__pa2d.ctrl, 15),
  }));

  const halo = await page.evaluate(() => {
    const c = document.getElementById('screen');
    const ctx = c.getContext('2d');
    const mx = Atomics.load(window.__pa2d.ctrl, 13), my = Atomics.load(window.__pa2d.ctrl, 14);
    const d = ctx.getImageData(Math.max(0, mx - 40), Math.max(0, my - 40), 80, 80).data;
    let lit = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 60) lit++;
    return lit;
  });

  // text region top-left should contain glyphs
  const textPixels = await page.evaluate(() => {
    const c = document.getElementById('screen');
    const d = c.getContext('2d').getImageData(20, 16, 320, 80).data;
    let lit = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 200) lit++;
    return lit;
  });

  const t0 = Date.now();
  await page.click('#close');
  await sleep(600);
  const closed = await page.evaluate(() => ({
    status: document.getElementById('status').textContent,
    closed: Atomics.load(window.__pa2d.ctrl, 5),
  }));

  console.log(JSON.stringify({
    frames: b - a, seconds: 2, fps: +((b - a) / 2).toFixed(1),
    mouseState, haloPixels: halo, textPixels,
    close: { ...closed, ms: Date.now() - t0 },
    errors,
  }, null, 2));
  await browser.close();
})().catch((e) => { console.error('FAILED', e); process.exit(1); });