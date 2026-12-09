// Page-side harness: owns the <canvas>, paces frames through shared memory,
// forwards input into the ring buffer and keeps the worker fed.

const EVENT_CAP = 512;
const OFF_CTRL = 0;
const OFF_KEYS = 128;
const OFF_MOUSE = 384;
// 浏览器 MouseEvent.button：0=左 1=中 2=右
// pa2d 的约定（对齐 Win32）：0=左 1=右 2=中
// 不转换的话「右键」会被当成中键，所有依赖右键的操作（比如扫雷插旗）全部失效。
const domButton = (b) => (b === 2 ? 1 : b === 1 ? 2 : 0);

// 手指轻点可能在一帧内就完成「按下 + 抬起」，而游戏是按帧轮询 mouseDown() 的，
// 这一下会完全看不到。所以抬起后延迟一小会儿再清状态，保证至少被采样到一次。
const TAP_HOLD_MS = 60;
const OFF_EVENTS = 512;
const OFF_PIXELS = 16384;
const MAX_W = 1920, MAX_H = 1080;
const SAB_SIZE = OFF_PIXELS + MAX_W * MAX_H * 4;

// ---------------------------------------------------------------- 上屏
//
// 光栅始终在 CPU（wasm）里算，这里只负责把算好的像素送到 <canvas>。
//
// 为什么必须先拷一份：ImageData 不允许建在 SharedArrayBuffer 上，
// 而帧是在 worker 里写进共享内存的。这条规则集中在这里，
// 两处 launch 都只调 present()。
//
// 试过用 WebGL 当出口（texSubImage2D + 全屏四边形），实测更慢：
// 800x600 下 present 调用 0.61ms vs 2D 的 0.37ms。原因是 texSubImage2D
// 同样会把像素同步拷进驱动内存，而 putImageData 写的是 canvas 后备存储，
// 浏览器可以直接共享给合成器。所以这里只有 2D 一条路。
function make2DPresenter(canvas) {
  const ctx = canvas.getContext('2d', { alpha: false });
  let copyBuf = null;
  return {
    kind: '2d',
    present(bytes, w, h) {
      if (canvas.width !== w || canvas.height !== h) {
        canvas.width = w;
        canvas.height = h;
      }
      let src = bytes;
      // ImageData 不接受 SharedArrayBuffer，共享内存来的帧必须先拷一份
      if (typeof SharedArrayBuffer !== 'undefined' && bytes.buffer instanceof SharedArrayBuffer) {
        const need = w * h * 4;
        if (!copyBuf || copyBuf.length !== need) copyBuf = new Uint8ClampedArray(need);
        copyBuf.set(bytes.subarray(0, need));
        src = copyBuf;
      } else if (!(src instanceof Uint8ClampedArray)) {
        src = new Uint8ClampedArray(src.buffer, src.byteOffset, w * h * 4);
      }
      ctx.putImageData(new ImageData(src, w, h), 0, 0);
    },
  };
}

// 上屏出口。
//
// ImageData 只能建在非共享内存上，所以共享内存来的帧必须先拷一份；
// 这段逻辑集中在这里，两处 launch 都只调 present()。
function createPresenter(canvas) {
  return make2DPresenter(canvas);
}
export async function startPlayground({ canvas, status, closeBtn, jsUrl, wasmUrl, assets, onLog, onFps }) {
    // 右键在画布上不要弹浏览器菜单 —— 扫雷这类游戏要用右键插旗
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  const shm = new SharedArrayBuffer(SAB_SIZE);
  const ctrl = new Int32Array(shm, OFF_CTRL, 32);
  const keys = new Uint8Array(shm, OFF_KEYS, 256);
  const mouse = new Int32Array(shm, OFF_MOUSE, 4);
  const events = new Int32Array(shm, OFF_EVENTS, EVENT_CAP * 6);
  const frame = new Uint8Array(shm, OFF_PIXELS);
  const presenter = createPresenter(canvas);

  let painted = 0;
  let stopped = false;
  let fpsFrames = 0;
  let fpsLast = performance.now();

  const worker = new Worker(new URL('./worker.js', import.meta.url));

  const setStatus = (text, kind) => {
    if (!status) return;
    status.textContent = text;
    status.dataset.kind = kind || '';
  };

  function pushEvent(t, a, b, c, d, e) {
    const head = Atomics.load(ctrl, 6);
    const base = (head % EVENT_CAP) * 6;
    events[base] = t; events[base + 1] = a; events[base + 2] = b;
    events[base + 3] = c; events[base + 4] = d; events[base + 5] = e;
    Atomics.store(ctrl, 6, head + 1);
    Atomics.add(ctrl, 10, 1);
    Atomics.notify(ctrl, 10);
  }

  function paint() {
    if (stopped) return;
    const seq = Atomics.load(ctrl, 3);
    if (seq !== painted) {
      const w = Atomics.load(ctrl, 1);
      const h = Atomics.load(ctrl, 2);
      const bytes = w * h * 4;
      if (w > 0 && h > 0 && bytes <= frame.length) {
        // 这帧交给上屏；SAB 来的数据会在 present 内部拷一份
        presenter.present(frame.subarray(0, bytes), w, h);
        painted = seq;
        Atomics.store(ctrl, 4, seq);
        Atomics.notify(ctrl, 4);
      } else {
        painted = seq;
        Atomics.store(ctrl, 4, seq);
        Atomics.notify(ctrl, 4);
      }
      fpsFrames++;
      const now = performance.now();
      if (now - fpsLast >= 500) {
        const fps = Math.round((fpsFrames * 1000) / (now - fpsLast));
        fpsFrames = 0;
        fpsLast = now;
        onFps && onFps(fps);
      }
    }
    requestAnimationFrame(paint);
  }

  worker.onmessage = (ev) => {
    const m = ev.data;
    console.log('[pa2d]', m.type, m.text || '');
    if (m.type === 'canvas') {
      if (m.title) document.title = `${m.title} · PA2D Playground`;
      setStatus(`运行中 · ${m.w}×${m.h}`, 'run');
    } else if (m.type === 'log') {
      onLog && onLog('log', m.text);
    } else if (m.type === 'err') {
      onLog && onLog('err', m.text);
    } else if (m.type === 'boot') {
      setStatus('正在启动 wasm…', 'run');
    } else if (m.type === 'exit') {
      stopped = true;
      setStatus(m.code === 0 ? '程序已结束' : `程序退出（code ${m.code}）`, m.code === 0 ? 'done' : 'err');
      onLog && onLog('log', `exit ${m.code}${m.abort ? ' — ' + m.abort : ''}`);
    }
  };

  worker.postMessage({
    type: 'init', shm,
    // 素材：字符串是站点自带图片的路径，{url,name} 是用户上传的本地图片
    assets: (assets || []).map((a) => (typeof a === 'string'
      ? new URL(a, document.baseURI).href
      : { url: a.url, name: a.name })),
    jsUrl: new URL(jsUrl, document.baseURI).href,
    wasmUrl: new URL(wasmUrl, document.baseURI).href,
  });

  // ---- input ----------------------------------------------------------
  const toLocal = (e) => {
    const r = canvas.getBoundingClientRect();
    const x = Math.round((e.clientX - r.left) * (canvas.width / r.width));
    const y = Math.round((e.clientY - r.top) * (canvas.height / r.height));
    return [x, y];
  };

  const vkOf = (e) => {
    if (e.key.length === 1) return e.key.toUpperCase().charCodeAt(0);
    const map = {
      Escape: 27, Space: 32, Enter: 13, Tab: 9, Backspace: 8, Shift: 16,
      Control: 17, Alt: 18, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40,
      Delete: 46, Home: 36, End: 35, PageUp: 33, PageDown: 34,
    };
    return map[e.key] || 0;
  };

  canvas.addEventListener('pointermove', (e) => {
    const [x, y] = toLocal(e);
    Atomics.store(ctrl, 13, x); Atomics.store(ctrl, 14, y); Atomics.store(ctrl, 15, 1);
    pushEvent(2, x, y, -2, 0, 0);
  });
  canvas.addEventListener('pointerleave', () => {
    Atomics.store(ctrl, 15, 0);
    pushEvent(2, 0, 0, -3, 0, 0);
  });
  // 统一用 Pointer Events（鼠标 / 触摸 / 触屏笔）。
  // 手机上点画布不会合成 mousedown，必须自己接触摸。
  canvas.addEventListener('pointerdown', (e) => {
    canvas.focus();
    const [x, y] = toLocal(e);
    const b = domButton(e.button);   // 浏览器 0左/1中/2右 -> pa2d 0左/1右/2中
    mouse[b] = 1;
    pushEvent(2, x, y, b, 1, 0);
  });
  const releasePointer = (e) => {
    const [x, y] = toLocal(e);
    const b = domButton(e.button);
    // 轻点可能在一帧内完成按下+抬起，延迟一点再清状态，保证被轮询到
    setTimeout(() => {
      mouse[b] = 0;
      pushEvent(2, x, y, b, 0, 0);
    }, TAP_HOLD_MS);
  };
  window.addEventListener('pointerup', releasePointer);
  window.addEventListener('pointercancel', releasePointer);
  canvas.addEventListener('wheel', (e) => {
    e.preventDefault();
    const [x, y] = toLocal(e);
    pushEvent(2, x, y, -1, 0, e.deltaY < 0 ? 120 : -120);
  }, { passive: false });

  canvas.tabIndex = 0;
  canvas.addEventListener('keydown', (e) => {
    const vk = vkOf(e);
    if (!vk) return;
    if ([32, 37, 38, 39, 40, 9].includes(vk)) e.preventDefault();
    if (keys[vk]) return;
    keys[vk] = 1;
    pushEvent(1, vk, 1, 0, 0, 0);
    if (e.key.length === 1) pushEvent(3, e.key.charCodeAt(0), 0, 0, 0, 0);
  });
  canvas.addEventListener('keyup', (e) => {
    const vk = vkOf(e);
    if (!vk) return;
    keys[vk] = 0;
    pushEvent(1, vk, 0, 0, 0, 0);
  });
  canvas.addEventListener('focus', () => pushEvent(5, 1, 0, 0, 0, 0));
  canvas.addEventListener('blur', () => pushEvent(5, 0, 0, 0, 0, 0));

  if (closeBtn) {
    closeBtn.addEventListener('click', () => {
      Atomics.store(ctrl, 5, 1);
      Atomics.add(ctrl, 10, 1);
      Atomics.notify(ctrl, 10);
      setStatus('正在关闭…', 'done');
    });
  }

  requestAnimationFrame(paint);
  return {
    ctrl,
    worker,
    focus: () => canvas.focus(),
    key: (vk, down) => {
      if (vk <= 0 || vk > 255) return;
      const want = down ? 1 : 0;
      if (keys[vk] === want) return;
      keys[vk] = want;
      pushEvent(1, vk, want, 0, 0, 0);
    },
    stop: () => { stopped = true; worker.terminate(); },
  };
}

// ---------------------------------------------------------------------------
// Legacy path: no SharedArrayBuffer. Frames arrive as transferred buffers and
// input is forwarded with postMessage; the worker yields between frames via
// asyncify, so messages are processed without shared memory.
// ---------------------------------------------------------------------------
export async function startLegacy({ canvas, status, jsUrl, wasmUrl, assets, onLog, onFps }) {
    // 右键在画布上不要弹浏览器菜单 —— 扫雷这类游戏要用右键插旗
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());
  const presenter = createPresenter(canvas);
  let latest = null;
  let stopped = false;
  let fpsFrames = 0;
  let fpsLast = performance.now();
  let painted = false;

  const worker = new Worker(new URL('./worker-legacy.js', import.meta.url));

  const setStatus = (text, kind) => {
    if (!status) return;
    status.textContent = text;
    status.dataset.kind = kind || '';
  };

  function paint() {
    if (stopped) return;
    if (latest) {
      const { w, h, buf } = latest;
      latest = null;
      if (w > 0 && h > 0) {
        presenter.present(new Uint8Array(buf), w, h);
        painted = true;
        fpsFrames++;
        const now = performance.now();
        if (now - fpsLast >= 500) {
          onFps && onFps(Math.round((fpsFrames * 1000) / (now - fpsLast)));
          fpsFrames = 0;
          fpsLast = now;
        }
      }
    }
    requestAnimationFrame(paint);
  }

  worker.onmessage = (ev) => {
    const m = ev.data;
    if (m.type === 'frame') {
      latest = { w: m.w | 0, h: m.h | 0, buf: m.buf };
    } else if (m.type === 'canvas') {
      if (m.title) document.title = `${m.title} · PA2D Playground`;
      setStatus(`运行中 · ${m.w}×${m.h}`, 'run');
    } else if (m.type === 'log') {
      onLog && onLog('log', m.text);
    } else if (m.type === 'err') {
      onLog && onLog('err', m.text);
    } else if (m.type === 'boot') {
      setStatus('正在启动 wasm（兼容模式）…', 'run');
    } else if (m.type === 'exit') {
      stopped = true;
      setStatus(m.code === 0 ? '程序已结束' : `程序退出（code ${m.code}）`, m.code === 0 ? 'done' : 'err');
      onLog && onLog('log', `exit ${m.code}${m.abort ? ' — ' + m.abort : ''}`);
    }
  };

  const send = (msg) => { if (!stopped) worker.postMessage(msg); };

  worker.postMessage({
    type: 'init',
    // 素材：字符串是站点自带图片的路径，{url,name} 是用户上传的本地图片
    assets: (assets || []).map((a) => (typeof a === 'string'
      ? new URL(a, document.baseURI).href
      : { url: a.url, name: a.name })),
    jsUrl: new URL(jsUrl, document.baseURI).href,
    wasmUrl: new URL(wasmUrl, document.baseURI).href,
  });

  const toLocal = (e) => {
    const r = canvas.getBoundingClientRect();
    return [
      Math.round((e.clientX - r.left) * (canvas.width / Math.max(1, r.width))),
      Math.round((e.clientY - r.top) * (canvas.height / Math.max(1, r.height))),
    ];
  };

  const vkOf = (e) => {
    if (e.key.length === 1) return e.key.toUpperCase().charCodeAt(0);
    const map = {
      Escape: 27, Space: 32, Enter: 13, Tab: 9, Backspace: 8, Shift: 16,
      Control: 17, Alt: 18, ArrowLeft: 37, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40,
      Delete: 46, Home: 36, End: 35, PageUp: 33, PageDown: 34,
    };
    return map[e.key] || 0;
  };

  // 统一用 Pointer Events：鼠标、触摸、触屏笔都走这里。
  // 只监听 mouse 事件的话，手机上点画布不会产生 mousedown（会被当成滚动手势），
  // 五子棋、塔防这类靠点击的游戏在移动端就完全点不动。
  canvas.addEventListener('pointermove', (e) => {
    const [x, y] = toLocal(e);
    send({ type: 'input', kind: 'mouse', x, y, inside: 1 });
  });
  canvas.addEventListener('pointerleave', () => send({ type: 'input', kind: 'mouse', x: 0, y: 0, inside: 0, button: -3 }));
  canvas.addEventListener('pointerdown', (e) => {
    canvas.focus();
    const [x, y] = toLocal(e);
    send({ type: 'input', kind: 'mouse', x, y, button: domButton(e.button), down: 1, inside: 1 });
  });
  // pointerup 挂在 window 上：手指滑出画布再松开也要能收到
  // pointerup 挂在 window 上：手指滑出画布再松开也要能收到
  const releasePointer = (e) => {
    const [x, y] = toLocal(e);
    const b = domButton(e.button);
    // 轻点可能在一帧内完成按下+抬起，延迟一点再清状态，保证被轮询到
    setTimeout(() => send({ type: 'input', kind: 'mouse', x, y, button: b, down: 0 }), TAP_HOLD_MS);
  };
  window.addEventListener('pointerup', releasePointer);
  window.addEventListener('pointercancel', releasePointer);
  canvas.addEventListener('wheel', (e) => {
    e.preventDefault();
    const [x, y] = toLocal(e);
    send({ type: 'input', kind: 'mouse', x, y, button: -1, wheel: e.deltaY < 0 ? 120 : -120 });
  }, { passive: false });

  canvas.tabIndex = 0;
  canvas.addEventListener('keydown', (e) => {
    const vk = vkOf(e);
    if (!vk) return;
    if ([32, 37, 38, 39, 40, 9].includes(vk)) e.preventDefault();
    send({ type: 'input', kind: 'key', vk, down: 1, ch: e.key.length === 1 ? e.key.charCodeAt(0) : 0 });
  });
  canvas.addEventListener('keyup', (e) => {
    const vk = vkOf(e);
    if (vk) send({ type: 'input', kind: 'key', vk, down: 0 });
  });
  canvas.addEventListener('focus', () => send({ type: 'input', kind: 'focus', on: 1 }));
  canvas.addEventListener('blur', () => send({ type: 'input', kind: 'focus', on: 0 }));

  requestAnimationFrame(paint);
  return {
    worker,
    legacy: true,
    painted: () => painted,
    focus: () => canvas.focus(),
    key: (vk, down) => { if (vk > 0 && vk <= 255) send({ type: 'input', kind: 'key', vk, down: down ? 1 : 0 }); },
    stop: () => { stopped = true; latest = null; worker.terminate(); },
  };
}

// 供离线测试使用：直接用同一个画布分别驱动两种出口，比对像素
export { createPresenter };
