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
  await p.goto('https://prismarch.cn/new/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(6000);

  const lit = () => p.evaluate(() => {
    const c = document.getElementById('hero-canvas');
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let n = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) n++;
    return n;
  });
  const before = await lit();
  const fps1 = await p.evaluate(() => document.getElementById('hero-fps').textContent);

  // 切到代码 tab，改一行，运行
  await p.evaluate(() => {
    const t = [...document.querySelectorAll('.tab, [data-tab], button')].find((b) => b.textContent.trim() === '代码');
    if (t) t.click();
  });
  await sleep(600);
  const hasEditor = await p.evaluate(() => {
    const ed = document.querySelector('textarea');
    return ed ? { len: ed.value.length, first: ed.value.slice(0, 40) } : null;
  });
  await p.evaluate(() => {
    const ed = document.querySelector('textarea');
    if (!ed) return;
    ed.value = ed.value.replace('"Prism"', '"Prism Hero"');
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await p.evaluate(() => {
    const btn = [...document.querySelectorAll('button')].find((b) => b.textContent.trim() === '运行');
    if (btn) btn.click();
  });
  await sleep(9000);
  const after = await lit();
  const fps2 = await p.evaluate(() => document.getElementById('hero-fps').textContent);
  console.log(JSON.stringify({ before, fps1, hasEditor, after, fps2, errs: errs.slice(0, 3) }));
  await b.close();
})().catch((e) => { console.error('FATAL', e); process.exit(1); });