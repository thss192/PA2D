// Migrates the three legacy API reference pages into /new/docs/api/.
// Content markup is preserved; the shell, TOC and styles are new.
const fs = require('fs');
const path = require('path');
const puppeteer = require('puppeteer-core');

const PAGES = [
  { id: 'canvas_api', slug: 'canvas', title: 'Canvas 类', icon: '▧', desc: '画布、图像操作、形状绘制、文字与混合' },
  { id: 'shape_api', slug: 'shape', title: 'Shape 类', icon: '△', desc: 'Style、Point 与 Line / Circle / Rect 等图形对象' },
  { id: 'window_api', slug: 'window', title: 'Window 类', icon: '▭', desc: '窗口、事件循环、输入状态、菜单与剪贴板' },
];

const NAV = `<nav class="nav">
  <div class="wrap nav-in">
    <a class="brand" href="../../"><span class="brand-mark"></span>PrismArch</a>
    <div class="nav-links">
      <a href="../../">首页</a>
      <a class="active" href="../../docs/">文档</a>
      <a href="../../examples/">示例</a>
      <a href="../../playground/">Playground</a>
      <a href="../../#download">下载</a>
      <a class="nav-cta" href="../../playground/">开始写代码</a>
    </div>
  </div>
</nav>`;

const FOOT = `<footer>
  <div class="wrap foot-in">
    <span>© 2026 PrismArch · PA2D 1.0</span>
    <span class="foot-links"><a href="../../">首页</a><a href="../../docs/">文档</a><a href="../../devlog/">开发日志</a><a href="/">旧版站点</a></span>
  </div>
</footer>`;

(async () => {
  const browser = await puppeteer.launch({
    executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
    headless: 'new',
    args: ['--no-sandbox', '--ignore-certificate-errors'],
  });
  const page = await browser.newPage();
  const outDir = path.join('site', 'docs', 'api');
  fs.mkdirSync(outDir, { recursive: true });

  const meta = [];
  for (const cfg of PAGES) {
    await page.goto(`https://prismarch.cn/page/${cfg.id}.html`, { waitUntil: 'load', ignoreHTTPSErrors: true });
    const data = await page.evaluate(() => {
      const src = document.querySelector('.api-content-container');
      const c = src.cloneNode(true);

      // --- code blocks: keep highlighted lines, drop the line-number table ---
      c.querySelectorAll('pre.api-code-block').forEach((pre) => {
        const codeLines = [...pre.querySelectorAll('.hljs-ln-code')];
        const body = codeLines.length ? codeLines.map((l) => l.innerHTML).join('\n') : pre.innerHTML;
        const wrap = document.createElement('div');
        wrap.className = 'code';
        wrap.innerHTML = '<button class="copy" type="button">复制</button><pre><code class="language-cpp">' + body + '</code></pre>';
        (pre.closest('.api-code-block-wrapper') || pre).replaceWith(wrap);
      });
      c.querySelectorAll('.api-code-header, .api-copy-btn').forEach((e) => e.remove());

      // --- decorative icons depend on a CDN; typography carries the page ---
      c.querySelectorAll('i.fas, i.far, i.fa').forEach((e) => e.remove());

      // --- links: sibling pages + legacy home ---
      const map = {
        'canvas_api.html': 'canvas.html',
        'shape_api.html': 'shape.html',
        'window_api.html': 'window.html',
        '../index.html': '../../',
        '../logo.png': '/logo.png',
        '../favicon.svg': '/new/assets/favicon.svg',
      };
      c.querySelectorAll('a[href]').forEach((a) => {
        const h = a.getAttribute('href');
        if (map[h]) a.setAttribute('href', map[h]);
        else if (h.startsWith('../')) a.setAttribute('href', '/' + h.slice(3));
      });
      c.querySelectorAll('img[src^="../"]').forEach((img) => {
        img.setAttribute('src', '/' + img.getAttribute('src').slice(3));
      });

      // --- TOC from the section wrappers ---
      const toc = [];
      c.querySelectorAll('.api-section').forEach((sec) => {
        const h2 = sec.querySelector('h2');
        if (!h2) return;
        const id = sec.id || (h2.parentElement && h2.parentElement.id) || h2.id;
        if (!id) return;
        if (!sec.id) sec.id = id;
        toc.push({ id, text: h2.textContent.replace(/\s+/g, ' ').trim() });
      });

      // every in-page anchor must resolve
      const ids = new Set([...c.querySelectorAll('[id]')].map((e) => e.id));
      const broken = [...c.querySelectorAll('a[href^="#"]')]
        .map((a) => a.getAttribute('href').slice(1))
        .filter((h) => h && !ids.has(h));

      return {
        title: document.title.replace(/\s*-.*$/, '').trim(),
        h1: (c.querySelector('h1') || {}).textContent?.trim() || '',
        toc,
        broken: [...new Set(broken)],
        html: c.innerHTML,
        counts: {
          h2: c.querySelectorAll('h2').length,
          h3: c.querySelectorAll('h3').length,
          table: c.querySelectorAll('table').length,
          code: c.querySelectorAll('.code').length,
          chars: c.innerHTML.length,
        },
      };
    });
    meta.push({ ...cfg, ...data, toc: data.toc });
    fs.writeFileSync(path.join('tools', 'legacy', cfg.id + '.clean.html'), data.html);
    console.log(cfg.slug, JSON.stringify({ counts: data.counts, toc: data.toc.length, broken: data.broken }));
  }

  // ---- write pages ----
  for (const p of meta) {
    const tocHtml = p.toc
      .map((t) => `<a href="#${t.id}">${t.text}</a>`)
      .join('\n        ');
    const others = meta
      .filter((x) => x.slug !== p.slug)
      .map((x) => `<a href="./${x.slug}.html">${x.title}</a>`)
      .join('');

    const html = `<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>${p.title} · PA2D 文档</title>
<link rel="icon" href="/new/assets/favicon.svg" type="image/svg+xml">
<link rel="stylesheet" href="../../assets/site.css">
<link rel="stylesheet" href="../../assets/api-docs.css">
</head>
<body>
${NAV}
<main class="wrap api-page">
  <aside class="api-side">
    <div class="api-side-box">
      <a class="api-home" href="../">← 文档首页</a>
      <h4>本页目录</h4>
      <nav class="api-toc">
        ${tocHtml}
      </nav>
      <h4>其他类</h4>
      <nav class="api-toc">${others}</nav>
      <a class="api-legacy" href="/page/${p.id}.html">旧版页面 ↗</a>
    </div>
  </aside>
  <article class="api-body">
${p.html}
  </article>
</main>
${FOOT}
<script src="../../assets/api-docs.js" defer></script>
</body>
</html>
`;
    fs.writeFileSync(path.join(outDir, p.slug + '.html'), html);
  }

  // ---- index ----
  const cards = meta
    .map(
      (p) => `    <a class="api-card" href="./${p.slug}.html">
      <span class="api-card-icon">${p.icon}</span>
      <h3>${p.title}</h3>
      <p>${p.desc}</p>
      <span class="api-card-meta">${p.counts.h2} 节 · ${p.counts.table} 张速查表</span>
    </a>`
    )
    .join('\n');

  const index = `<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>API 参考 · PA2D 文档</title>
<link rel="icon" href="/new/assets/favicon.svg" type="image/svg+xml">
<link rel="stylesheet" href="../../assets/site.css">
<link rel="stylesheet" href="../../assets/api-docs.css">
</head>
<body>
${NAV}
<main class="wrap api-index">
  <span class="eyebrow"><span class="dot"></span>API Reference</span>
  <h1 class="title" style="font-size:clamp(28px,3.4vw,40px)">逐方法参考</h1>
  <p class="lede">从旧版页面迁移过来的完整 API 表：构造参数、返回值、调用示例都保留，界面换成新版样式。</p>
  <div class="api-cards">
${cards}
  </div>
  <div class="note" style="margin-top:32px">
    Web 端与桌面端的差异（菜单 no-op、图片需预加载、等待事件的阻塞语义）见
    <a href="../#limits">文档 · 限制与差异</a>。旧版页面仍可访问，迁移完成前内容以本页为准。
  </div>
</main>
${FOOT}
</body>
</html>
`;
  fs.writeFileSync(path.join(outDir, 'index.html'), index);
  fs.writeFileSync(path.join('tools', 'legacy', 'meta.json'), JSON.stringify(meta.map(({ html, ...r }) => r), null, 1));
  console.log('written', meta.length, 'pages + index');
  await browser.close();
})().catch((e) => { console.error(e); process.exit(1); });