const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const MOBILE = {
  width: 412, height: 915, isMobile: true, hasTouch: true, deviceScaleFactor: 2,
};

function countPixels(page) {
  return page.evaluate(() => {
    const c = document.getElementById('screen') || document.getElementById('hero-canvas');
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let lit = 0;
    for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
    return { w: c.width, h: c.height, lit };
  });
}

(async () => {
  const b = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const result = {};

  // A. 无 SAB：改代码 -> 运行 -> legacy 编译产物
  {
    const p = await b.newPage();
    await p.setUserAgent('Mozilla/5.0 (Linux; Android 10) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/86.0 Mobile Safari/537.36');
    await p.setViewport(MOBILE);
    await p.evaluateOnNewDocument(() => {
      Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
    });
    const errs = [];
    p.on('pageerror', (e) => errs.push(e.message));
    await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
    await sleep(6000);
    const before = await countPixels(p);

    await p.evaluate(() => {
      const ed = document.getElementById('editor');
      ed.value = ed.value.replace('float speed = 8.5f * k;', 'float speed = 8.5f * k; // edited');
    });
    await p.click('#run');
    await sleep(14000);
    const after = await countPixels(p);
    const status = await p.evaluate(() => ({
      st: document.getElementById('pg-status').textContent.trim(),
      fps: document.getElementById('pg-fps').textContent.trim(),
      log: document.getElementById('pg-log').textContent.trim().slice(0, 200),
    }));
    result.mobileEditRun = { before, after, status, errs: errs.slice(0, 3) };
    await p.screenshot({ path: 'preview-legacy-edit.png' });
    await p.close();
  }

  // B. 无 SAB：首页
  {
    const p = await b.newPage();
    await p.setUserAgent('Mozilla/5.0 (Linux; Android 10) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/86.0 Mobile Safari/537.36');
    await p.setViewport(MOBILE);
    await p.evaluateOnNewDocument(() => {
      Object.defineProperty(window, 'SharedArrayBuffer', { get: () => undefined, configurable: true });
    });
    const errs = [];
    p.on('pageerror', (e) => errs.push(e.message));
    await p.goto('https://prismarch.cn/new/', { waitUntil: 'load', ignoreHTTPSErrors: true });
    await sleep(7000);
    result.heroLegacy = {
      status: await p.evaluate(() => document.getElementById('hero-status').textContent.trim()),
      fps: await p.evaluate(() => document.getElementById('hero-fps').textContent.trim()),
      pixels: await countPixels(p),
      errs: errs.slice(0, 3),
    };
    await p.screenshot({ path: 'preview-legacy-hero.png' });
    await p.close();
  }

  // C. 正常浏览器（有 SAB）回归
  {
    const p = await b.newPage();
    await p.setViewport({ width: 1440, height: 1000 });
    const errs = [];
    p.on('pageerror', (e) => errs.push(e.message));
    await p.goto('https://prismarch.cn/new/playground/?ex=game', { waitUntil: 'load', ignoreHTTPSErrors: true });
    await sleep(6000);
    result.desktopSimd = {
      status: await p.evaluate(() => document.getElementById('pg-status').textContent.trim()),
      fps: await p.evaluate(() => document.getElementById('pg-fps').textContent.trim()),
      pixels: await countPixels(p),
      errs: errs.slice(0, 3),
    };
    await p.close();
  }

  console.log(JSON.stringify(result, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });