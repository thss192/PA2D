const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';

(async () => {
  const b = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'],
  });
  const p = await b.newPage();
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  await p.goto('https://prismarch.cn/new/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(7000);
  const info = await p.evaluate(() => {
    const box = (sel) => {
      const el = document.querySelector(sel);
      if (!el) return null;
      const r = el.getBoundingClientRect();
      return { y: Math.round(r.top + scrollY), h: Math.round(r.height) };
    };
    const cv = document.getElementById('hero-canvas');
    let lit = 0;
    if (cv) {
      const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
      for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
    }
    return {
      canvasY: box('#hero-canvas'),
      labY: box('.lab') || box('.hero-lab') || box('.stage'),
      fps: (document.getElementById('hero-fps') || {}).textContent || '',
      lit,
      h1: box('h1'),
    };
  });
  console.log(JSON.stringify(info), 'errs', JSON.stringify(errs));
  await p.screenshot({ path: 'preview-home-mobile.png' });
  await b.close();
})().catch((e) => { console.error('FATAL', e); process.exit(1); });