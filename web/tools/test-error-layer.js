const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';

(async () => {
  const b = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 1440, height: 900 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  await p.goto('https://prismarch.cn/new/playground/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(4000);

  await p.evaluate(() => {
    const ed = document.getElementById('editor');
    ed.value = ed.value.replace('float mx = 400, my = 300;', 'float mx = 400, my = 300');
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await p.evaluate(() => document.getElementById('check-now').click());
  let info = null;
  for (let i = 0; i < 40; i++) {
    await sleep(500);
    info = await p.evaluate(() => {
      const layer = document.getElementById('err-layer');
      const lines = [...layer.querySelectorAll('.eline')];
      return {
        n: lines.length,
        tops: lines.map((l) => l.style.top),
        height: layer.style.height,
        gutter: document.querySelectorAll('.gutter .gl.err').length,
        diags: document.querySelectorAll('#diag-list li').length,
      };
    });
    if (info.n > 0) break;
  }
  console.log('LAYER', JSON.stringify(info));

  // 滚动编辑器，高亮层应跟随
  const scroll = await p.evaluate(async () => {
    const ed = document.getElementById('editor');
    ed.scrollTop = 120;
    ed.dispatchEvent(new Event('scroll'));
    await new Promise((r) => setTimeout(r, 100));
    return {
      transform: getComputedStyle(document.getElementById('err-layer')).transform,
      editorScroll: ed.scrollTop,
    };
  });
  console.log('SCROLL', JSON.stringify(scroll));

  // 修复后高亮应消失
  await p.evaluate(() => {
    const ed = document.getElementById('editor');
    ed.value = ed.value.replace('float mx = 400, my = 300\n', 'float mx = 400, my = 300;\n');
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await p.evaluate(() => document.getElementById('check-now').click());
  await sleep(4000);
  const cleared = await p.evaluate(() => ({
    n: document.querySelectorAll('#err-layer .eline').length,
    hidden: document.getElementById('diag').hidden,
  }));
  console.log('CLEARED', JSON.stringify(cleared), 'errs', JSON.stringify(errs.slice(0, 3)));
  await p.screenshot({ path: 'preview-ux-error.png' });
  await b.close();
})().catch((e) => { console.error('FATAL', e); process.exit(1); });