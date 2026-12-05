const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });

  // 模拟微信内置浏览器 + 没有 SAB
  const p = await b.newPage();
  await p.setUserAgent('Mozilla/5.0 (iPhone; CPU iPhone OS 15_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Mobile/15E148 MicroMessenger/8.0.40(0x1800282b) NetType/WIFI Language/zh_CN');
  await p.setViewport({ width: 390, height: 844, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  await p.evaluateOnNewDocument(() => {
    Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
  });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(4000);

  const state = await p.evaluate(() => ({
    status: document.getElementById('pg-status').textContent.trim(),
    help: document.querySelector('.sab-help') ? document.querySelector('.sab-help').innerText.replace(/\n+/g, ' | ') : '',
    shot: !!document.querySelector('.sab-shot'),
    copyBtn: !!document.getElementById('sab-copy'),
    log: document.getElementById('pg-log').textContent.trim().split('\n').slice(0, 3),
  }));
  await p.screenshot({ path: 'preview-mobile-sab.png' });
  console.log(JSON.stringify({ state, errs }, null, 1));

  // hero 同样条件
  const h = await b.newPage();
  await h.setUserAgent('Mozilla/5.0 (iPhone; CPU iPhone OS 15_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Mobile/15E148 MicroMessenger/8.0.40');
  await h.setViewport({ width: 390, height: 844, isMobile: true, hasTouch: true, deviceScaleFactor: 2 });
  await h.evaluateOnNewDocument(() => {
    Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
  });
  await h.goto('https://prismarch.cn/new/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(3000);
  console.log(JSON.stringify(await h.evaluate(() => ({
    status: document.getElementById('hero-status').textContent.trim(),
    hint: document.getElementById('stage-hint').textContent.trim(),
  })), null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });