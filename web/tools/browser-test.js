// Headless smoke test: load the playground, let it run, then inspect the canvas.
const puppeteer = require('puppeteer-core');

const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const URL = 'http://127.0.0.1:8099/wasm/runtime/index.html';

(async () => {
  const browser = await puppeteer.launch({
    executablePath: CHROME,
    headless: 'new',
    args: ['--no-sandbox', '--disable-gpu', '--enable-features=SharedArrayBuffer'],
  });
  const page = await browser.newPage();
  const logs = [];
  page.on('console', (m) => logs.push(`[${m.type()}] ${m.text()}`));
  page.on('pageerror', (e) => logs.push(`[pageerror] ${e.message}`));
  await page.goto(URL, { waitUntil: 'load', timeout: 30000 });
  await new Promise((r) => setTimeout(r, 4000));

  const state = await page.evaluate(() => {
    const c = document.getElementById('screen');
    const ctx = c.getContext('2d');
    const d = ctx.getImageData(0, 0, c.width, c.height).data;
    let nonBg = 0, bright = 0, sum = [0, 0, 0];
    for (let i = 0; i < d.length; i += 4) {
      const r = d[i], g = d[i + 1], b = d[i + 2];
      sum[0] += r; sum[1] += g; sum[2] += b;
      if (r + g + b > 40) nonBg++;
      if (r + g + b > 400) bright++;
    }
    const n = d.length / 4;
    return {
      w: c.width, h: c.height, nonBg, bright,
      mean: sum.map((v) => Math.round(v / n)),
      status: document.getElementById('status').textContent,
      log: document.getElementById('log').textContent.slice(0, 800),
    };
  });
  console.log(JSON.stringify(state, null, 2));
  console.log('--- console ---');
  console.log(logs.slice(0, 25).join('\n'));
  await browser.close();
})().catch((e) => { console.error('TEST FAILED', e); process.exit(1); });