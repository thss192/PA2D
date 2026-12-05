// End-to-end test against the deployed site: landing render + playground + server compile.
const puppeteer = require('puppeteer-core');
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const BASE = 'https://prismarch.cn/new';
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

const CUSTOM = `#include <pa2d.h>
using namespace pa2d;
int main() {
    Window win(640, 480, "Remote");
    Canvas c(640, 480, 0xFF000000);
    win.show();
    for (int i = 0; !win.isClosed(); ++i) {
        c.clear(0xFF120008);
        c.rect(80, 80, 480, 320, 0xFFE03040_fill);
        c.circle(320, 240, 90 + (i % 20), 0xCC6EE7F9_fill);
        c.text(24, 24, "server compiled", 22, 0xFFFFFFFF);
        win.render(c);
    }
    return 0;
}
`;

async function stats(page, sel) {
  return page.evaluate((s) => {
    const c = document.querySelector(s);
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let lit = 0, red = 0;
    for (let i = 0; i < d.length; i += 4) {
      if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
      if (d[i] > 150 && d[i + 1] < 100) red++;
    }
    return { w: c.width, h: c.height, lit, red };
  }, sel);
}

(async () => {
  const browser = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--disable-gpu', '--ignore-certificate-errors'],
  });
  const out = { errors: [] };
  const p = await browser.newPage();
  p.on('pageerror', (e) => out.errors.push('pageerror: ' + e.message));
  p.on('console', (m) => { if (m.type() === 'error') out.errors.push('console: ' + m.text()); });

  await p.goto(BASE + '/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(3000);
  out.landing = await stats(p, '#hero-canvas');
  out.landingStatus = await p.evaluate(() => document.getElementById('hero-status').textContent);

  await p.goto(BASE + '/playground/', { waitUntil: 'load' });
  await sleep(3000);
  out.playgroundInitial = await stats(p, '#screen');

  await p.evaluate((code) => {
    const ed = document.getElementById('editor');
    ed.value = code;
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  }, CUSTOM);
  await p.click('#run');

  for (let i = 0; i < 30; i++) {
    await sleep(1000);
    const st = await p.evaluate(() => document.getElementById('pg-status').textContent);
    if (st.includes('运行中') && !st.includes('启动')) break;
    if (st.includes('失败') || st.includes('未就绪')) break;
  }
  await sleep(1500);
  out.afterCompile = await stats(p, '#screen');
  out.pgStatus = await p.evaluate(() => document.getElementById('pg-status').textContent);
  out.log = await p.evaluate(() => document.getElementById('pg-log').textContent);
  console.log(JSON.stringify(out, null, 2));
  await browser.close();
})().catch((e) => { console.error('FAILED', e); process.exit(1); });