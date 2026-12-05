const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function paddleCenter(p) {
  return p.evaluate(() => {
    const c = document.getElementById('hero-canvas');
    const ctx = c.getContext('2d');
    const y = 540;
    const d = ctx.getImageData(0, y, c.width, 1).data;
    let sum = 0, n = 0;
    for (let x = 0; x < c.width; x++) {
      const i = x * 4;
      if (d[i] < 150 && d[i + 1] > 180 && d[i + 2] > 200) { sum += x; n++; }
    }
    return n ? Math.round(sum / n) : -1;
  });
}

const lit = (p) => p.evaluate(() => {
  const c = document.getElementById('hero-canvas');
  const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
  let n = 0;
  for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) n++;
  return n;
});

const status = (p) => p.evaluate(() => document.getElementById('hero-status').textContent.trim());

(async () => {
  const b = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 1440, height: 1100 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  p.on('console', (m) => { if (m.type() === 'error') errs.push(m.text()); });

  await p.goto('https://prismarch.cn/new/', { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(3500);

  const out = {};
  out.initial = { status: await status(p), lit: await lit(p) };

  // keyboard: hold ArrowRight, paddle should move right
  await p.click('#hero-canvas');
  const x0 = await paddleCenter(p);
  await p.keyboard.down('ArrowRight');
  await sleep(600);
  await p.keyboard.up('ArrowRight');
  await sleep(120);
  const x1 = await paddleCenter(p);
  out.keyboard = { x0, x1, moved: x1 - x0 };

  // launch ball with space
  await p.keyboard.press('Space');
  await sleep(900);
  out.afterLaunch = { status: await status(p), lit: await lit(p) };

  // switch to code tab
  await p.click('.lab-tab[data-view="code"]');
  await sleep(400);
  out.codeTab = await p.evaluate(() => ({
    editorVisible: !document.getElementById('stage-code').hidden,
    canvasHidden: document.getElementById('hero-canvas').hidden,
    chars: document.getElementById('hero-editor').value.length,
    lines: document.getElementById('hero-editor').value.split('\n').length,
    gutter: document.getElementById('hero-gutter-inner').textContent.trimEnd().split('\n').length,
    runBtnVisible: !document.getElementById('stage-run').hidden,
  }));

  // edit: double paddle speed
  await p.evaluate(() => {
    const ed = document.getElementById('hero-editor');
    ed.value = ed.value.replace('float speed = 8.5f * k;', 'float speed = 17.0f * k;');
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });

  // switch back to game -> should compile and run
  const t0 = Date.now();
  await p.click('.lab-tab[data-view="game"]');
  let st = '';
  for (let i = 0; i < 60; i++) {
    await sleep(1000);
    st = await status(p);
    if (st.includes('运行中') || st.includes('失败')) break;
  }
  out.recompile = { status: st, ms: Date.now() - t0, lit: await lit(p) };

  // speed check after edit
  await p.click('#hero-canvas');
  await sleep(200);
  const y0 = await paddleCenter(p);
  await p.keyboard.down('ArrowRight');
  await sleep(600);
  await p.keyboard.up('ArrowRight');
  await sleep(120);
  const y1 = await paddleCenter(p);
  out.speedAfterEdit = { y0, y1, moved: y1 - y0 };

  // error path: break the code, switch tab
  await p.click('.lab-tab[data-view="code"]');
  await sleep(300);
  await p.evaluate(() => {
    const ed = document.getElementById('hero-editor');
    ed.value = '#include <pa2d.h>\nint main() { this_is_broken; }';
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await p.click('.lab-tab[data-view="game"]');
  for (let i = 0; i < 40; i++) {
    await sleep(1000);
    st = await status(p);
    if (st.includes('失败')) break;
  }
  out.errorPath = {
    status: st,
    backToCode: await p.evaluate(() => !document.getElementById('stage-code').hidden),
  };

  // restore example and recompile for a clean screenshot
  await p.click('.lab-tab[data-view="code"]');
  await sleep(200);
  await p.click('#stage-reset');
  await p.click('.lab-tab[data-view="game"]');
  for (let i = 0; i < 60; i++) {
    await sleep(1000);
    st = await status(p);
    if (st.includes('运行中')) break;
  }
  await sleep(800);
  out.final = { status: st, lit: await lit(p) };
  await p.screenshot({ path: 'preview-hero-game.png' });

  console.log(JSON.stringify({ out, errs }, null, 1));
  await b.close();
})().catch((e) => { console.error(e); process.exit(1); });