const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';

const boxes = (page) => page.evaluate(() => {
  const box = (sel) => {
    const el = document.querySelector(sel);
    if (!el) return null;
    const r = el.getBoundingClientRect();
    return { x: Math.round(r.x), y: Math.round(r.y), w: Math.round(r.width), h: Math.round(r.height) };
  };
  return {
    vw: innerWidth, vh: innerHeight,
    tools: box('.pg-tools'),
    bar: box('.pg-bar'),
    editor: box('.editor-wrap'),
    canvas: box('.pg-canvas-wrap'),
    log: box('.pg-log'),
    diag: box('#diag'),
    touch: box('.pg-touch'),
    hint: (() => { const e = document.querySelector('.pg-tools-hint'); return e ? getComputedStyle(e).display : 'none'; })(),
    fab: (() => {
      const e = document.getElementById('run-fab');
      if (!e) return null;
      const r = e.getBoundingClientRect();
      return { display: getComputedStyle(e).display, y: Math.round(r.y), x: Math.round(r.x), text: e.textContent };
    })(),
    overflowX: document.documentElement.scrollWidth > innerWidth,
    fps: document.getElementById('pg-fps').textContent,
  };
});

(async () => {
  const b = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'],
  });

  for (const [label, vp] of [
    ['desktop', { width: 1440, height: 900 }],
    ['mobile', { width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 }],
  ]) {
    const p = await b.newPage();
    const errs = [];
    p.on('pageerror', (e) => errs.push(e.message));
    await p.setViewport(vp);
    await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
    await sleep(7000);
    console.log(label, JSON.stringify(await boxes(p)), 'errs', JSON.stringify(errs));
    if (label === 'mobile') await p.screenshot({ path: 'preview-ux-mobile.png' });
    await p.close();
  }
  await b.close();
})().catch((e) => { console.error('FATAL', e); process.exit(1); });