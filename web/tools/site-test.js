// Verifies the new site pages render and the playground runs.
const puppeteer = require('puppeteer-core');
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const BASE = 'http://127.0.0.1:8100';
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function canvasStats(page, sel) {
  return page.evaluate((s) => {
    const c = document.querySelector(s);
    const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
    let lit = 0, bright = 0;
    for (let i = 0; i < d.length; i += 4) {
      const v = d[i] + d[i + 1] + d[i + 2];
      if (v > 40) lit++;
      if (v > 400) bright++;
    }
    return { w: c.width, h: c.height, lit, bright };
  }, sel);
}

(async () => {
  const browser = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--disable-gpu'],
  });
  const out = {};
  const errors = [];

  const landing = await browser.newPage();
  landing.on('pageerror', (e) => errors.push('landing: ' + e.message));
  landing.on('console', (m) => { if (m.type() === 'error') errors.push('landing: ' + m.text()); });
  await landing.goto(BASE + '/', { waitUntil: 'load' });
  await sleep(3000);
  out.landing = await canvasStats(landing, '#hero-canvas');
  out.landingTitle = await landing.title();
  out.landingStatus = await landing.evaluate(() => document.getElementById('hero-status').textContent);

  const docs = await browser.newPage();
  docs.on('pageerror', (e) => errors.push('docs: ' + e.message));
  await docs.goto(BASE + '/docs/', { waitUntil: 'load' });
  out.docsSections = await docs.evaluate(() => document.querySelectorAll('.doc h2').length);

  const pg = await browser.newPage();
  pg.on('pageerror', (e) => errors.push('pg: ' + e.message));
  pg.on('console', (m) => { if (m.type() === 'error') errors.push('pg: ' + m.text()); });
  await pg.goto(BASE + '/playground/', { waitUntil: 'load' });
  await sleep(3000);
  out.playground = await canvasStats(pg, '#screen');
  out.pgStatus = await pg.evaluate(() => document.getElementById('pg-status').textContent);
  out.editorLines = await pg.evaluate(() => document.getElementById('editor').value.split('\n').length);

  // switch example
  await pg.select('#examples', '1');
  await sleep(2500);
  out.tour = await canvasStats(pg, '#screen');
  out.tourStatus = await pg.evaluate(() => document.getElementById('pg-status').textContent);

  out.errors = errors;
  console.log(JSON.stringify(out, null, 2));
  await browser.close();
})().catch((e) => { console.error('FAILED', e); process.exit(1); });