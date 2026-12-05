const puppeteer = require('puppeteer-core');
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const CHROME = 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe';
const URL = 'https://prismarch.cn/new/playground/';

const countPixels = (page) => page.evaluate(() => {
  const c = document.getElementById('screen');
  const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
  let lit = 0;
  for (let i = 0; i < d.length; i += 4) if (d[i] + d[i + 1] + d[i + 2] > 40) lit++;
  return lit;
});

(async () => {
  const b = await puppeteer.launch({
    executablePath: CHROME, headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'],
  });
  const p = await b.newPage();
  await p.setViewport({ width: 1440, height: 900, deviceScaleFactor: 1 });
  const errs = [];
  p.on('pageerror', (e) => errs.push(e.message));
  p.on('console', (m) => { if (m.type() === 'error') errs.push('console: ' + m.text()); });
  await p.goto(URL, { waitUntil: 'load', ignoreHTTPSErrors: true });
  await sleep(4500);

  const ui = await p.evaluate(() => ({
    aiPanel: !!document.querySelector('.ai-panel, #ai-log, #ai-input'),
    chips: [...document.querySelectorAll('.chip[data-snippet]')].map((b) => b.dataset.snippet),
    diagHidden: document.getElementById('diag').hidden,
    status: document.getElementById('pg-status').textContent,
  }));
  console.log('UI', JSON.stringify(ui));

  // 1. 片段插入：把光标放到文件末尾，点「圆」
  await p.evaluate(() => {
    const ed = document.getElementById('editor');
    ed.focus();
    ed.setSelectionRange(ed.value.length, ed.value.length);
  });
  await p.click('.chip[data-snippet="circle"]');
  const inserted = await p.evaluate(() => {
    const ed = document.getElementById('editor');
    return { tail: ed.value.slice(-60), pos: ed.selectionStart };
  });
  console.log('INSERT', JSON.stringify(inserted));

  // 2. Tab 缩进
  await p.evaluate(() => {
    const ed = document.getElementById('editor');
    ed.focus();
    ed.setSelectionRange(ed.value.length, ed.value.length);
  });
  await p.keyboard.press('Enter');
  await p.keyboard.type('int x=1;');
  await p.keyboard.press('Home');
  await p.keyboard.press('Tab');
  const tabbed = await p.evaluate(() => {
    const ed = document.getElementById('editor');
    const i = ed.value.lastIndexOf('int x=1;');
    return ed.value.slice(i - 4, i + 8);
  });
  console.log('TAB', JSON.stringify(tabbed));

  // 3. 造一个语法错误：去掉 demo 里第一处分号
  const broken = await p.evaluate(() => {
    const ed = document.getElementById('editor');
    const i = ed.value.indexOf('float mx = 400, my = 300;');
    ed.value = ed.value.slice(0, i + 24) + ed.value.slice(i + 25);
    ed.dispatchEvent(new Event('input', { bubbles: true }));
    return ed.value.slice(i, i + 40);
  });
  console.log('BROKEN', JSON.stringify(broken));
  await p.evaluate(() => document.getElementById('check-now').click());
  let diag = null;
  for (let i = 0; i < 40; i++) {
    await sleep(500);
    diag = await p.evaluate(() => {
      const items = [...document.querySelectorAll('#diag-list li')];
      return {
        hidden: document.getElementById('diag').hidden,
        n: items.length,
        first: items[0] ? items[0].textContent : '',
        errRows: document.querySelectorAll('.gutter .gl.err').length,
      };
    });
    if (!diag.hidden && diag.n > 0) break;
  }
  console.log('DIAG', JSON.stringify(diag));

  // 4. 点第一条诊断，光标应跳到对应行
  const jumped = await p.evaluate(async () => {
    const li = document.querySelector('#diag-list li');
    if (!li) return null;
    li.click();
    await new Promise((r) => setTimeout(r, 200));
    const ed = document.getElementById('editor');
    const before = ed.value.slice(0, ed.selectionStart);
    return { line: before.split('\n').length, focused: document.activeElement === ed, scrollTop: ed.scrollTop };
  });
  console.log('JUMP', JSON.stringify(jumped));

  // 5. 修复并运行：恢复分号，改标题，Ctrl+Enter
  await p.evaluate(() => {
    const ed = document.getElementById('editor');
    const i = ed.value.indexOf('float mx = 400, my = 300');
    ed.value = ed.value.slice(0, i) + 'float mx = 400, my = 300;' + ed.value.slice(i + 'float mx = 400, my = 300'.length);
    ed.value = ed.value.replace(/canvas\.circle\(400, 300, 80[\s\S]*$/, '');
    ed.value = ed.value.replace('"Prism"', '"Prism UX"');
    ed.dispatchEvent(new Event('input', { bubbles: true }));
  });
  await p.keyboard.down('Control');
  await p.keyboard.press('Enter');
  await p.keyboard.up('Control');
  let built = null;
  for (let i = 0; i < 80; i++) {
    await sleep(500);
    built = await p.evaluate(() => ({
      build: document.getElementById('pg-build').textContent,
      hidden: document.getElementById('pg-build').hidden,
      status: document.getElementById('pg-status').textContent,
    }));
    if (built.build && built.build.includes('编译') && !built.build.includes('不可用')) break;
  }
  await sleep(2500);
  const lit = await countPixels(p);
  console.log('BUILD', JSON.stringify(built), 'lit', lit);
  console.log('ERRORS', JSON.stringify(errs.slice(0, 5)));

  await p.screenshot({ path: 'preview-ux-desktop.png', fullPage: false });
  await b.close();
})().catch((e) => { console.error('FATAL', e); process.exit(1); });