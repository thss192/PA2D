const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const out = {};
  for (const ex of ['demo', 'tour', 'image']) {
    const p = await b.newPage();
    await p.setUserAgent('Mozilla/5.0 (Linux; Android 10) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/86.0 Mobile Safari/537.36');
    await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
    await p.evaluateOnNewDocument(() => {
      Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
    });
    const errs = [];
    p.on('pageerror', (e) => errs.push(e.message));
    await p.goto('https://prismarch.cn/new/playground/?ex=' + ex, { waitUntil: 'load', ignoreHTTPSErrors: true });
    await sleep(9000);
    out[ex] = await p.evaluate(() => {
      const c = document.getElementById('screen');
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      let lit = 0;
      for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
      return {
        status: document.getElementById('pg-status').textContent.trim(),
        fps: document.getElementById('pg-fps').textContent.trim(),
        lit,
        log: document.getElementById('pg-log').textContent.trim().slice(0, 120),
      };
    });
    out[ex].errs = errs.slice(0, 3);
    if (ex === 'tour') await p.screenshot({ path: 'preview-legacy-tour.png' });
    await p.close();
  }
  console.log(JSON.stringify(out, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });