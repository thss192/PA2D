const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  await p.goto('https://prismarch.cn/new/playground/?ex=game&nosimd=1', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(5000);

  await p.evaluate(() => {
    window.__ev = [];
    const btn = document.querySelector('#pg-touch button[data-key="39"]');
    window.__btn = btn;
    for (const t of ['pointerdown', 'pointerup', 'touchstart', 'mousedown']) {
      btn.addEventListener(t, (e) => window.__ev.push(t + ':' + (e.pointerId ?? '')));
      document.addEventListener(t, (e) => window.__ev.push('doc-' + t), true);
    }
  });

  const box = await (await p.$('#pg-touch button[data-key="39"]')).boundingBox();
  await p.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
  await p.mouse.down();
  await sleep(300);
  await p.mouse.up();
  await sleep(300);

  const events = await p.evaluate(() => window.__ev);
  const topEl = await p.evaluate(({ x, y }) => {
    const el = document.elementFromPoint(x, y);
    return el ? el.id + '/' + el.tagName + '/' + el.className : 'none';
  }, { x: box.x + box.width / 2, y: box.y + box.height / 2 });
  console.log(JSON.stringify({ events, topEl, box }));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });