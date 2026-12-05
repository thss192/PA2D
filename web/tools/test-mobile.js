const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const out = {};

  // 1) 桌面：每帧耗时拆解
  const p = await b.newPage();
  await p.setViewport({ width: 1440, height: 1100 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });
  await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(5000);
  out.desktop = await p.evaluate(() => ({
    isolated: self.crossOriginIsolated,
    sab: typeof SharedArrayBuffer !== 'undefined',
    simd: (() => { try { return WebAssembly.validate(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, 1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 10, 9, 1, 7, 0, 65, 0, 253, 15, 26, 11])); } catch (e) { return false; } })(),
    fps: document.getElementById('pg-fps').textContent.trim(),
    canvas: [document.getElementById('screen').width, document.getElementById('screen').height],
    ua: navigator.userAgent.slice(0, 60),
  }));
  out.errs = errs;
  await p.close();

  // 2) iPhone 模拟：看是否报错、有没有画面
  const iphone = await b.newPage();
  await iphone.setUserAgent('Mozilla/5.0 (iPhone; CPU iPhone OS 16_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/16.6 Mobile/15E148 Safari/604.1');
  await iphone.setViewport({ width: 390, height: 844, deviceScaleFactor: 3, isMobile: true, hasTouch: true });
  const merrs = [];
  iphone.on('pageerror', (e) => merrs.push(e.message));
  iphone.on('console', (m) => { if (m.type() === 'error') merrs.push(m.text()); });
  await iphone.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(8000);
  out.mobile = await iphone.evaluate(() => {
    const c = document.getElementById('screen');
    let lit = 0;
    try {
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
    } catch (e) { lit = -1; }
    return {
      isolated: self.crossOriginIsolated,
      sab: typeof SharedArrayBuffer !== 'undefined',
      status: document.getElementById('pg-status').textContent.trim(),
      fps: document.getElementById('pg-fps').textContent.trim(),
      lit,
      errText: document.querySelector('.pg-log') ? document.querySelector('.pg-log').textContent.slice(0, 200) : '',
      scrollW: document.scrollingElement.scrollWidth,
      innerW: innerWidth,
    };
  });
  out.mobileErrs = merrs.slice(0, 8);
  await iphone.screenshot({ path: 'preview-mobile.png', fullPage: false });
  await iphone.close();

  console.log(JSON.stringify(out, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });