// Playground controller: example switching, runtime lifecycle, compile API.
import { startPlayground, startLegacy } from './runtime/main.js';

// 内置示例全部来自 examples/，和官网上那 18 个游戏是同一份源码。
// 源码文本由 sync-web.ps1 在打包时从 examples/<id>.cpp 生成到 assets/src/<id>.txt，
// 所以这里不需要再内联一份 —— 以前内联的那几份已经随着演示换血失效了。
const EXAMPLES = [
  { id: 'snake',    name: '贪吃蛇 · 网格与固定步长',   codeUrl: '../assets/src/snake.txt',    code: '', assets: [] },
  { id: 'breakout', name: '打砖块 · 反弹角度',          codeUrl: '../assets/src/breakout.txt', code: '', assets: [] },
  { id: 'tetris',   name: '俄罗斯方块 · 方阵与旋转',    codeUrl: '../assets/src/tetris.txt',   code: '', assets: [] },
  { id: 'jump',     name: '平台跳跃 · AABB 碰撞',       codeUrl: '../assets/src/jump.txt',     code: '', assets: [] },
];

const $ = (id) => document.getElementById(id);
const editor = $('editor');
const select = $('examples');
const statusEl = $('pg-status');
const logEl = $('pg-log');
const canvas = $('screen');
const gutterInner = $('gutter-inner');
const gutter = $('gutter');
let errorLines = new Set();

function updateGutter() {
  const n = editor.value.split('\n').length;
  if (gutterInner.dataset.n !== String(n)) {
    gutterInner.dataset.n = String(n);
    let out = '';
    for (let i = 1; i <= n; i++) out += `<div class="gl" data-l="${i}">${i}</div>`;
    gutterInner.innerHTML = out;
  }
  paintMarks();
}
function syncGutter() {
  gutterInner.style.transform = `translateY(${-editor.scrollTop}px)`;
  const layer = document.getElementById('err-layer');
  if (layer) layer.style.transform = `translateY(${-editor.scrollTop}px)`;
}
editor.addEventListener('scroll', syncGutter);
editor.addEventListener('input', updateGutter);

function encodeCode(code) {
  const bytes = new TextEncoder().encode(code);
  let bin = '';
  for (let i = 0; i < bytes.length; i += 0x8000) {
    bin += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  }
  return btoa(bin).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}
function decodeCode(s) {
  const bin = atob(s.replace(/-/g, '+').replace(/_/g, '/'));
  const bytes = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) bytes[i] = bin.charCodeAt(i);
  return new TextDecoder().decode(bytes);
}

// ---------------------------------------------------------------- 本地图片素材
// 用户选的本机图片不进服务器：用 blob: URL 交给运行时，worker 自己解码。
// 这样 C++ 里 loadImage(buf, "僵尸.png") 就能直接用 —— 对初学者，这比配资源目录友好得多。
const userAssets = [];          // { name, url }
const assetsBar = document.getElementById('pg-assets');

function renderAssets() {
  if (!assetsBar) return;
  assetsBar.hidden = userAssets.length === 0;
  assetsBar.textContent = '';
  if (!userAssets.length) return;
  const hint = document.createElement('span');
  hint.className = 'pg-assets-hint';
  hint.textContent = '素材（代码里用文件名读取）：';
  assetsBar.appendChild(hint);
  for (const a of userAssets) {
    const chip = document.createElement('span');
    chip.className = 'pg-asset';
    chip.title = '点击移除';
    chip.textContent = a.name;
    chip.addEventListener('click', () => {
      const i = userAssets.indexOf(a);
      if (i >= 0) { URL.revokeObjectURL(a.url); userAssets.splice(i, 1); renderAssets(); }
    });
    assetsBar.appendChild(chip);
  }
}

// 运行/编译时一并交给运行时
const allAssets = () => [...(current && current.assets ? current.assets : []), ...userAssets];

let current = null;
let running = null;
let dirty = false;
let compiling = false;

// 浏览器能力：老设备可能没有 WASM SIMD 或 SharedArrayBuffer
const CAP = (() => {
  let simd = false;
  try {
    simd = WebAssembly.validate(new Uint8Array([
      0, 97, 115, 109, 1, 0, 0, 0, 1, 4, 1, 96, 0, 0, 3, 2, 1, 0,
      10, 9, 1, 7, 0, 65, 0, 253, 15, 26, 11,
    ]));
  } catch {}
  return { simd, sab: typeof SharedArrayBuffer !== 'undefined' };
})();

// 调试用：?nosimd=1 强制走标量版，模拟不支持 SIMD 的旧浏览器
if (new URLSearchParams(location.search).has('nosimd')) CAP.simd = false;

function buildUrl(id, ext) {
  const suffix = !CAP.sab ? '-legacy' : CAP.simd ? '' : '-scalar';
  return `../assets/build/${id}${suffix}.${ext}`;
}
const start = (opts) => (CAP.sab ? startPlayground : startLegacy)(opts);

function log(kind, text) {
  logEl.textContent += `${kind === 'err' ? '! ' : '·'} ${text}\n`;
  logEl.scrollTop = logEl.scrollHeight;
  if (logEl.textContent.length > 6000) logEl.textContent = logEl.textContent.slice(-4000);
}

function setStatus(text, kind) {
  statusEl.textContent = text;
  statusEl.dataset.kind = kind || '';
}

function stopRuntime() {
  if (running && running.stop) {
    try { running.stop(); } catch {}
  }
  running = null;
}

// 没有 SharedArrayBuffer 时给出可操作的说明，并在画布上盖一层静态截图
function uaEnv() {
  const ua = navigator.userAgent;
  const ios = /OS (\d+)[._](\d+)/.exec(ua);
  const android = /Android (\d+(?:\.\d+)?)/i.exec(ua);
  const wx = /MicroMessenger\/([\d.]+)/i.exec(ua);
  const qq = /QQBrowser\/([\d.]+)/i.exec(ua);
  const weibo = /Weibo/i.test(ua);
  const safari = /Version\/([\d.]+).*Safari/.exec(ua);
  const chrome = /Chrome\/([\d.]+)/.exec(ua);
  let browser = '未知浏览器';
  if (wx) browser = `微信内置浏览器 ${wx[1]}`;
  else if (qq) browser = `QQ 浏览器 ${qq[1]}`;
  else if (weibo) browser = '微博内置浏览器';
  else if (/Firefox\/([\d.]+)/.test(ua)) browser = 'Firefox ' + RegExp.$1;
  else if (chrome && !/OPR|Edg/.test(ua)) browser = `Chrome ${chrome[1]}`;
  else if (safari) browser = `Safari ${safari[1]}`;
  return {
    ua, browser, wechat: !!wx, qq: !!qq, weibo,
    os: ios ? `iOS ${ios[1]}.${ios[2]}` : android ? `Android ${android[1]}` : /Windows/.test(ua) ? 'Windows' : /Mac OS X/.test(ua) ? 'macOS' : '未知系统',
    ios: ios ? `${ios[1]}.${ios[2]}` : '',
    android: android ? android[1] : '',
  };
}

let legacyShown = false;

function showLegacyFallback() {
  setStatus('当前浏览器不支持共享内存', 'err');
  const env = uaEnv();
  let advice;
  if (env.wechat) {
    advice = '你正在<b>微信内置浏览器</b>里打开。点右上角「···」→「在浏览器打开」，再用系统浏览器访问。';
  } else if (env.qq) {
    advice = '你正在<b>QQ / QQ 浏览器</b>里打开。请换成 Chrome 或 Safari 直接访问。';
  } else if (env.weibo) {
    advice = '你正在<b>微博内置浏览器</b>里打开。请用 Safari 或 Chrome 打开。';
  } else if (env.ios && parseFloat(env.ios) < 15.2) {
    advice = `你的系统是 iOS ${env.ios}，<b>需要 iOS 15.2 以上</b>才支持 WebAssembly 共享内存。`;
  } else {
    advice = '这个浏览器没有开启 <b>SharedArrayBuffer</b>。请使用 Safari 16.4+ 或 Chrome 92+ 直接打开本页。';
  }
  log('err', 'SharedArrayBuffer 不可用：' + (env.ios ? 'iOS ' + env.ios : env.android ? 'Android ' + env.android : '未知系统'));
  log('log', navigator.userAgent);
  if (legacyShown) return;
  legacyShown = true;

  const wrap = canvas.parentElement;
  if (wrap && !wrap.querySelector('.sab-shot')) {
    const shot = document.createElement('div');
    shot.className = 'sab-shot';
    shot.style.backgroundImage = 'url(../assets/shots/game.png)';
    wrap.appendChild(shot);
  }
  const help = document.createElement('div');
  help.className = 'sab-help';
  const diag = [
    `浏览器：${env.browser}`,
    `系统：${env.os}`,
    '共享内存：不可用（SharedArrayBuffer）',
    `WebAssembly SIMD：${CAP.simd ? '支持' : '不支持'}`,
    `页面：${location.href}`,
    `UA：${env.ua}`,
  ].join('\n');
  help.innerHTML = `<p>${advice}</p>` +
    `<dl class="sab-diag">` +
    `<dt>浏览器</dt><dd>${env.browser}</dd>` +
    `<dt>系统</dt><dd>${env.os}</dd>` +
    `<dt>共享内存</dt><dd class="bad">不可用</dd>` +
    `<dt>WASM SIMD</dt><dd>${CAP.simd ? '支持' : '不支持（将走标量版）'}</dd>` +
    `</dl>` +
    '<p class="sab-actions"><button type="button" class="mini" id="sab-copy">复制诊断信息</button>' +
    '<button type="button" class="mini" id="sab-link">复制本页链接</button>' +
    '<span class="sab-note">把诊断信息发给我就能定位</span></p>';
  ($('pg-log').parentElement).insertBefore(help, $('pg-log'));
  const copy = async (text, btn, okText) => {
    try { await navigator.clipboard.writeText(text); btn.textContent = okText; }
    catch { btn.textContent = '复制失败'; }
    setTimeout(() => { btn.textContent = btn.id === 'sab-copy' ? '复制诊断信息' : '复制本页链接'; }, 1600);
  };
  help.querySelector('#sab-copy').addEventListener('click', (e) => copy(diag, e.target, '已复制'));
  help.querySelector('#sab-link').addEventListener('click', (e) => copy(location.href, e.target, '已复制'));
}

async function launch(jsUrl, wasmUrl, assets = []) {
  stopRuntime();
  logEl.textContent = '';
  setStatus(CAP.sab ? '启动中…' : '启动中（兼容模式）…', 'run');
  // 与运行时保持一致地请求上下文参数，避免先拿到 alpha:true 的上下文。
  const ctx = canvas.getContext('2d', { alpha: false });
  ctx.fillStyle = '#0b0c10';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  try {
    running = await start({
      canvas, status: null, onLog: log,
      jsUrl, wasmUrl, assets,
      onFps: (fps) => { const el = $('pg-fps'); if (el) el.textContent = fps + ' fps'; },
    });
  } catch (e) {
    showLegacyFallback();
    return;
  }
  running.worker.addEventListener('message', (e) => {
    if (e.data.type === 'canvas') setStatus(`运行中 · ${e.data.w}×${e.data.h}`, 'run');
    if (e.data.type === 'exit') setStatus(e.data.code === 0 ? '程序结束' : `退出 ${e.data.code}`, e.data.code === 0 ? 'done' : 'err');
  });
  setStatus(CAP.sab ? '运行中' : '运行中 · 兼容模式', 'run');
}

async function loadExample(index, { keepCode = false } = {}) {
  current = EXAMPLES[index];
  if (!keepCode) {
    if (current.codeUrl && !current.code) {
      try { current.code = await (await fetch(current.codeUrl, { cache: 'no-store' })).text(); }
      catch { current.code = '// 示例源码加载失败，请刷新页面'; }
    }
    editor.value = current.code;
    // 每个示例各自的上次编辑
    try {
      const saved = localStorage.getItem(saveKey());
      if (saved && saved !== current.code) {
        editor.value = saved;
        log('log', '已恢复这个示例上次的修改；点「恢复示例」可以还原');
      }
    } catch {}
  }
  dirty = false;
  updateGutter();
  syncGutter();
  document.getElementById('check-banner').hidden = true;
  document.getElementById('diag').hidden = true;
  const bi = document.getElementById('pg-build');
  if (bi) bi.hidden = true;
  select.value = String(index);
  launch(buildUrl(current.id, 'js'), buildUrl(current.id, 'wasm'), allAssets()).catch((e) => {
    log('err', String(e));
    setStatus('加载失败', 'err');
  });
  setTimeout(() => runCheck(true), 400);
}

async function runEdited() {
  if (!current || compiling) return;
  if (editor.value.trim() === current.code.trim()) {
    launch(buildUrl(current.id, 'js'), buildUrl(current.id, 'wasm'), allAssets());
    return;
  }
  compiling = true;
  runBtn.disabled = true;
  runBtn.textContent = '编译中…';
  runFab.disabled = true;
  runFab.textContent = '编译中…';
  buildInfo.hidden = true;
  setStatus('编译中…', 'run');
  log('log', '提交到编译服务…');
  const t0 = performance.now();
  try {
    const res = await fetch('../api/compile', {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ code: editor.value, example: current.id, mode: !CAP.sab ? 'legacy' : CAP.simd ? 'simd' : 'scalar' }),
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) {
      log('err', data.error || `HTTP ${res.status}`);
      if (data.log) {
        log('log', '--- 编译器输出 ---');
        data.log.split('\n').slice(-8).forEach((line) => line.trim() && log('log', line.trim()));
      }
      setStatus('编译失败', 'err');
      showCompileError(data.log, data.error, res.status);
      return;
    }
    if (!data.js || !data.wasm) throw new Error('编译服务返回格式不正确');
    const spent = data.cached ? '缓存命中' : `${data.ms || Math.round(performance.now() - t0)} ms`;
    buildInfo.hidden = false;
    buildInfo.textContent = `编译 ${spent}`;
    buildInfo.dataset.kind = 'ok';
    log('log', `编译成功（${spent}）`);
    checkBanner.hidden = true;
    clearDiags();
    await launch(data.js, data.wasm, allAssets());
  } catch (e) {
    log('err', `编译服务不可用：${e.message}`);
    log('log', '预编译示例仍可直接运行；自定义代码需要编译服务在线。');
    setStatus('编译服务未就绪', 'err');
    buildInfo.hidden = false;
    buildInfo.textContent = '编译服务不可用';
    buildInfo.dataset.kind = 'err';
  } finally {
    compiling = false;
    runBtn.disabled = false;
    runBtn.textContent = '运行 (Ctrl+Enter)';
    runFab.disabled = false;
    runFab.textContent = '▶ 运行';
  }
}

EXAMPLES.forEach((ex, i) => {
  const opt = document.createElement('option');
  opt.value = String(i);
  opt.textContent = ex.name;
  select.appendChild(opt);
});

select.addEventListener('change', () => loadExample(Number(select.value)));
$('reset').addEventListener('click', () => { try { localStorage.removeItem(saveKey()); } catch {} loadExample(Number(select.value), { keepCode: false }); });
$('run').addEventListener('click', runEdited);

// ---------------------------------------------------------------- 本地图片
{
  const btn = $('assets');
  const input = $('asset-file');
  if (btn && input) {
    btn.addEventListener('click', () => input.click());
    // 从网址：拉下来变成 blob，和本地图片走同一条路，代码里用法完全一样
    const urlBtn = $('assets-url');
    if (urlBtn) {
      urlBtn.addEventListener('click', async () => {
        const url = prompt('图片网址（PNG / JPG / GIF）：', 'https://');
        if (!url || url === 'https://') return;
        const ok = await addImageFromUrl(url.trim());
        if (ok && current) {
          launch(buildUrl(current.id, 'js'), buildUrl(current.id, 'wasm'), allAssets()).catch(() => {});
          setStatus('图片已加载，按运行重试', 'run');
        }
      });
    }
    input.addEventListener('change', () => {
      let added = 0;
      for (const f of input.files || []) {
        if (!f.type.startsWith('image/')) continue;
        const dup = userAssets.findIndex((a) => a.name === f.name);
        if (dup >= 0) { URL.revokeObjectURL(userAssets[dup].url); userAssets.splice(dup, 1); }
        userAssets.push({ name: f.name, url: URL.createObjectURL(f) });
        added++;
      }
      input.value = '';
      renderAssets();
      if (added) log('log', `已加入 ${added} 张本地图片。代码里用文件名读取，例如 loadImage(buf, "僵尸.png")`);
    });
  }
}

// ---------------------------------------------------------------- 从网址加载
// 网页里的图片受同源策略约束：多数站点不允许被别的页面读取像素。
// 所以这里先 fetch（最好的情况），失败再退回 <img crossorigin>（有些站点放行这种），
// 两条都不行就明确告诉用户，而不是让代码里 loadImage 静默返回 false。
async function addImageFromUrl(url) {
  const name = decodeURIComponent(url.split('/').pop().split('?')[0]) || 'image.png';
  let blob = null;
  try {
    const res = await fetch(url, { mode: 'cors' });
    if (!res.ok) throw new Error('HTTP ' + res.status);
    blob = await res.blob();
  } catch {
    blob = await new Promise((resolve) => {
      const img = new Image();
      img.crossOrigin = 'anonymous';
      img.onload = () => {
        const cv = document.createElement('canvas');
        cv.width = img.naturalWidth;
        cv.height = img.naturalHeight;
        cv.getContext('2d').drawImage(img, 0, 0);
        cv.toBlob(resolve, 'image/png');
      };
      img.onerror = () => resolve(null);
      img.src = url;
    });
  }
  if (!blob) {
    log('err', `拉不到这张图：${url}`);
    log('log', '大概率是对方站点不允许跨域读取（CORS）。可以先把图片存到本机，再用「本地图片」。');
    return false;
  }
  const dup = userAssets.findIndex((a) => a.name === name);
  if (dup >= 0) { URL.revokeObjectURL(userAssets[dup].url); userAssets.splice(dup, 1); }
  userAssets.push({ name, url: URL.createObjectURL(blob) });
  renderAssets();
  log('log', `已从网址加入图片：${name}（代码里 loadImage(buf, "${name}")）`);
  return true;
}
// ---------------------------------------------------------------- 自动保存
// 初学最容易踩的坑之一是关掉标签页就丢了代码。存 localStorage，刷新自动恢复。
// 每个示例单独存一份：切换示例不会互相覆盖，回头还能接着改。
const saveKey = () => 'pa2d.playground.code.' + (current ? current.id : 'default');
let saveTimer = 0;
editor.addEventListener('input', () => {
  clearTimeout(saveTimer);
  saveTimer = setTimeout(() => {
    try { localStorage.setItem(saveKey(), editor.value); } catch {}
  }, 600);
});
editor.addEventListener('input', () => { dirty = true; });
editor.addEventListener('keydown', (e) => {
  if (e.key === 'Tab') {
    e.preventDefault();
    const s = editor.selectionStart;
    editor.value = editor.value.slice(0, s) + '    ' + editor.value.slice(editor.selectionEnd);
    editor.selectionStart = editor.selectionEnd = s + 4;
  }
  if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') { e.preventDefault(); runEdited(); }
});

const params = new URLSearchParams(location.search);
const initialIndex = Math.max(0, EXAMPLES.findIndex((e) => e.id === params.get('ex')));
loadExample(initialIndex);



// Share link: #code=<base64url> keeps the playground fully static.
function applyHash() {
  const m = location.hash.match(/^#code=(.+)$/);
  if (!m) return;
  try {
    editor.value = decodeCode(m[1]);
    dirty = true;
    updateGutter();
    syncGutter();
    setStatus('已载入分享代码，按运行编译', 'run');
  } catch {
    setStatus('分享链接解析失败', 'err');
  }
}
applyHash();
window.addEventListener('hashchange', applyHash);

$('share').addEventListener('click', async () => {
  const url = `${location.origin}${location.pathname}#code=${encodeCode(editor.value)}`;
  try {
    await navigator.clipboard.writeText(url);
    log('log', '分享链接已复制到剪贴板（打开即载入当前代码）');
  } catch {
    location.hash = 'code=' + encodeCode(editor.value);
    log('log', '剪贴板不可用：已把分享参数写进地址栏');
  }
});

// ---- 诊断：语法预检 + 点击行号定位 --------------------------------------
const checkBanner = $('check-banner');
const checkText = $('check-text');
const diagPanel = $('diag');
const diagList = $('diag-list');
const diagCount = $('diag-count');
const diagTitle = $('diag-title');
const buildInfo = $('pg-build');
const runBtn = $('run');
const runFab = $('run-fab');

let checkTimer = null;
let checking = false;
let lastCheckHash = null;
let lastCheckAt = 0;
let diags = [];

function codeHash(s) {
  let h = 5381;
  for (let i = 0; i < s.length; i++) h = ((h << 5) + h + s.charCodeAt(i)) | 0;
  return h;
}

function paintMarks() {
  for (const el of gutterInner.children) {
    el.classList.toggle('err', errorLines.has(Number(el.dataset.l)));
  }
  paintErrorLayer();
}

function paintErrorLayer() {
  const layer = document.getElementById('err-layer');
  if (!layer) return;
  layer.textContent = '';
  const cs = getComputedStyle(editor);
  const lh = parseFloat(cs.lineHeight) || 20.8;
  const pad = parseFloat(cs.paddingTop) || 14;
  const n = editor.value.split('\n').length;
  layer.style.height = (pad * 2 + n * lh) + 'px';
  for (const line of errorLines) {
    if (!line) continue;
    const d = document.createElement('div');
    d.className = 'eline';
    d.style.top = (pad + (line - 1) * lh) + 'px';
    d.style.height = lh + 'px';
    layer.appendChild(d);
  }
}

function clearDiags() {
  diags = [];
  errorLines = new Set();
  paintMarks();
  diagPanel.hidden = true;
  diagList.textContent = '';
}

function renderDiags(errors, title) {
  diags = (errors || []).filter((e) => e.severity !== 'warning').slice(0, 60);
  errorLines = new Set(diags.map((d) => d.line).filter(Boolean));
  paintMarks();
  diagList.textContent = '';
  if (!diags.length) {
    diagPanel.hidden = true;
    return;
  }
  diagTitle.textContent = title || '诊断';
  diagCount.textContent = `${diags.length} 条`;
  for (const d of diags) {
    const li = document.createElement('li');
    const ln = document.createElement('span');
    ln.className = 'diag-line';
    ln.textContent = d.line ? `第 ${d.line} 行` : '编译';
    const sev = document.createElement('span');
    sev.className = 'diag-sev';
    sev.textContent = d.severity || 'error';
    const msg = document.createElement('span');
    msg.className = 'diag-msg';
    msg.textContent = d.msg;
    li.append(ln, sev, msg);
    if (d.line) li.addEventListener('click', () => jumpToLine(d.line));
    diagList.appendChild(li);
  }
  diagPanel.hidden = false;
}

function jumpToLine(line) {
  const lines = editor.value.split('\n');
  const n = Math.min(Math.max(1, line), lines.length);
  let start = 0;
  for (let i = 0; i < n - 1; i++) start += lines[i].length + 1;
  editor.focus();
  editor.setSelectionRange(start, start + lines[n - 1].length);
  const lh = parseFloat(getComputedStyle(editor).lineHeight) || 20;
  editor.scrollTop = Math.max(0, (n - 3) * lh);
  syncGutter();
}

// "file:line:col: error: message" → 结构化诊断，供列表和行号复用。
function diagsFromLog(text) {
  const out = [];
  const pat = /^[^:\n]+:(\d+):(\d+):\s+(fatal error|error|warning|note):\s*(.*)$/;
  for (const line of String(text || '').split('\n')) {
    const m = pat.exec(line.trim());
    if (m) out.push({ line: Number(m[1]), col: Number(m[2]), severity: m[3], msg: m[4].slice(0, 300) });
  }
  return out;
}

function hideCheck() {
  checkBanner.hidden = true;
  clearDiags();
}

function showCheckErrors(errors, log, hash) {
  const list = (errors || []).filter((e) => e.severity !== 'warning');
  if (!list.length) { hideCheck(); return; }
  const first = list[0];
  checkText.textContent = (first.line ? `第 ${first.line} 行：` : '') + first.msg +
    (list.length > 1 ? `（共 ${list.length} 个错误）` : '');
  checkBanner.hidden = false;
  checkBanner.dataset.state = 'err';
  lastCheckHash = hash;
  renderDiags(list.length ? list : diagsFromLog(log), '语法检查');
}

function showCompileError(log, error, status) {
  const parsed = diagsFromLog(log);
  const fallback = [{ line: 0, col: 0, severity: 'error', msg: String(error || `HTTP ${status}`).slice(0, 300) }];
  checkText.textContent = '编译失败：' + (parsed[0] ? `第 ${parsed[0].line} 行 ` : '') +
    (parsed[0] ? parsed[0].msg : (error || `HTTP ${status}`));
  checkBanner.hidden = false;
  checkBanner.dataset.state = 'err';
  renderDiags(parsed.length ? parsed : fallback, '编译错误');
}

async function runCheck(force = false) {
  const code = editor.value;
  if (!code.trim() || checking) return;
  const h = codeHash(code);
  if (!force && h === lastCheckHash) return;
  const now = Date.now();
  if (!force && now - lastCheckAt < 4000) {
    clearTimeout(checkTimer);
    checkTimer = setTimeout(() => runCheck(false), 1500);
    return;
  }
  checking = true;
  lastCheckAt = now;
  checkBanner.hidden = false;
  checkBanner.dataset.state = 'busy';
  checkText.textContent = '语法检查中…';
  try {
    const res = await fetch('../api/check', {
      method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify({ code }),
    });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) {
      checkBanner.dataset.state = 'err';
      checkText.textContent = data.error || `检查失败 (${res.status})`;
      return;
    }
    if (data.ok) {
      hideCheck();
      if (statusEl.textContent.includes('检查')) setStatus('语法检查通过', 'run');
    } else {
      showCheckErrors(data.errors, data.log, h);
      setStatus(`发现 ${(data.errors || []).length} 个语法错误`, 'err');
    }
  } catch {
    checkBanner.dataset.state = 'err';
    checkText.textContent = '检查服务不可用';
  } finally {
    checking = false;
  }
}

function scheduleCheck() {
  clearTimeout(checkTimer);
  checkTimer = setTimeout(() => runCheck(false), 1200);
}

editor.addEventListener('input', () => { updateGutter(); scheduleCheck(); buildInfo.hidden = true; });
setTimeout(() => runCheck(false), 2500);

$('check-now').addEventListener('click', () => runCheck(true));
$('check-jump').addEventListener('click', () => {
  const first = diags.find((d) => d.line);
  if (first) jumpToLine(first.line);
});

// ---- 编辑增强：Tab 缩进、回车保持缩进、片段插入 --------------------------
editor.addEventListener('keydown', (e) => {
  if (e.key === 'Tab') {
    e.preventDefault();
    const { selectionStart: s, selectionEnd: en, value } = editor;
    if (s === en && !e.shiftKey) {
      editor.setRangeText('  ', s, en, 'end');
      return;
    }
    const from = value.lastIndexOf('\n', s - 1) + 1;
    const nl = value.indexOf('\n', en);
    const to = nl === -1 ? value.length : nl;
    const block = value.slice(from, to);
    const out = block.split('\n').map((l) => (e.shiftKey ? l.replace(/^ {1,2}/, '') : '  ' + l)).join('\n');
    editor.setRangeText(out, from, to, 'select');
    editor.setSelectionRange(from, from + out.length);
    updateGutter();
    return;
  }
  if (e.key === 'Enter' && !e.shiftKey && !e.ctrlKey && !e.metaKey) {
    const { selectionStart: s, value } = editor;
    const lineStart = value.lastIndexOf('\n', s - 1) + 1;
    const cur = value.slice(lineStart, s);
    let indent = /^\s*/.exec(cur)[0];
    if (/[{[(]\s*$/.test(cur)) indent += '  ';
    if (indent) {
      e.preventDefault();
      editor.setRangeText('\n' + indent, s, editor.selectionEnd, 'end');
      updateGutter();
    }
  }
});

const SNIPPETS = {
  circle: 'canvas.circle(400, 300, 80, 0xFF22D3EE_fill);',
  rect: 'canvas.rect(320, 220, 160, 120, 0xFFA78BFA_fill.radius(12));',
  text: 'canvas.text(32, 40, "Hello PA2D", 24, 0xFFF3F4F6, FontStyle::Bold);',
  line: 'canvas.line(80, 500, 720, 500, Style().stroke(0x66FFFFFF).width(2));',
  gradient: 'canvas.rect(0, 0, 800, 600, linearGradient(0, 0, 800, 600, {0xFFFF7A59, 0xFF6EE7F9}));',
  key: 'const Input in = loop.input();\nif (in.keyDown(37)) { /* 左 */ }\nif (in.keyDown(39)) { /* 右 */ }',
  loop: 'while (loop.next()) {\n  canvas.clear(0xFF0B0C10);\n  // 每帧绘制\n  loop.present(canvas);\n}',
};

function insertSnippet(name) {
  const code = SNIPPETS[name];
  if (!code) return;
  const s = editor.selectionStart;
  const lineStart = editor.value.lastIndexOf('\n', s - 1) + 1;
  const indent = /^\s*/.exec(editor.value.slice(lineStart, s))[0];
  const atLineStart = s === 0 || editor.value[s - 1] === '\n';
  const text = (atLineStart ? '' : '\n' + indent) +
    code.split('\n').map((l, i) => (i ? indent + l : l)).join('\n');
  editor.setRangeText(text, s, editor.selectionEnd, 'end');
  editor.focus();
  updateGutter();
  scheduleCheck();
}

runFab.addEventListener('click', () => runEdited());

document.querySelectorAll('.chip[data-snippet]').forEach((btn) => {
  btn.addEventListener('click', () => insertSnippet(btn.dataset.snippet));
});

// 触摸控制：按下写共享内存的按键表，轻点保持 130ms，避免按下/抬起落在同一帧
canvas.addEventListener('pointerdown', () => { if (running && running.focus) running.focus(); });
document.querySelectorAll('#pg-touch button').forEach((btn) => {
  const vk = Number(btn.dataset.key);
  let downAt = 0;
  let releaseTimer = 0;
  const down = (e) => {
    e.preventDefault();
    if (!running || !running.key) return;
    clearTimeout(releaseTimer);
    downAt = Date.now();
    running.key(vk, true);
    btn.setPointerCapture && e.pointerId != null && btn.setPointerCapture(e.pointerId);
  };
  const up = (e) => {
    if (e) e.preventDefault();
    if (!running || !running.key) return;
    const wait = Math.max(0, 130 - (Date.now() - downAt));
    clearTimeout(releaseTimer);
    releaseTimer = setTimeout(() => { if (running && running.key) running.key(vk, false); }, wait);
  };
  btn.addEventListener('pointerdown', down);
  btn.addEventListener('pointerup', up);
  btn.addEventListener('pointercancel', up);
  btn.addEventListener('pointerleave', up);
});
