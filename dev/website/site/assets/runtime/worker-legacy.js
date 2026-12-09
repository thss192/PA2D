// Legacy worker: for browsers without SharedArrayBuffer.
// Frames leave through postMessage; input arrives through postMessage and is
// consumed between asyncify yields inside render().

const EVENT_CAP = 512;

let L = null;

function pushEvent(t, a, b, c, d, e) {
  if (!L) return;
  if (L.events.length > EVENT_CAP) L.events.shift();
  L.events.push([t, a, b, c, d, e]);
}

async function loadAssets(urls) {
  for (const item of urls || []) {
    const url = typeof item === 'string' ? item : item.url;
    const name = typeof item === 'string' ? null : item.name;
    try {
      const res = await fetch(url);
      const bmp = await createImageBitmap(await res.blob());
      const cv = new OffscreenCanvas(bmp.width, bmp.height);
      const cx = cv.getContext('2d');
      cx.drawImage(bmp, 0, 0);
      const rgba = cx.getImageData(0, 0, bmp.width, bmp.height).data;
      const entry = { w: bmp.width, h: bmp.height, data: new Uint8Array(rgba) };
      L.images.set(url, entry);
      L.images.set(url.split('/').pop(), entry);
      if (name) L.images.set(name, entry);
    } catch (e) {
      console.warn('asset failed', url, e);
    }
  }
}

self.onmessage = async (ev) => {
  const d = ev.data;

  if (d.type === 'init') {
    L = {
      keys: new Uint8Array(256),
      mouse: new Int32Array(4),
      mouseX: 0, mouseY: 0, mouseIn: 0,
      events: [],
      closed: false,
      images: new Map(),
      measureCtx: new OffscreenCanvas(8, 8).getContext('2d'),
    };
    // text_raster / image_get 仍通过 globalThis.PA2D 取上下文，两个名字都指向同一份状态
    globalThis.PA2D_LEGACY = L;
    globalThis.PA2D = L;

    postMessage({ type: 'boot' });
    await loadAssets(d.assets);

    self.Module = {
      locateFile: (path) => (path.endsWith('.wasm') ? d.wasmUrl : path),
      print: (t) => postMessage({ type: 'log', text: t }),
      printErr: (t) => postMessage({ type: 'err', text: t }),
      onExit: (code) => postMessage({ type: 'exit', code: code | 0 }),
      onAbort: (what) => postMessage({ type: 'exit', code: -1, abort: String(what) }),
      onRuntimeInitialized: () => {
        postMessage({ type: 'ready' });
        try {
          // asyncify：_main 会在每次 emscripten_sleep 处提前返回，真正结束时
          // 也无法从 JS 侧拿到返回值，所以这里不报 exit，避免误报“已结束”。
          Module._main();
        } catch (e) {
          postMessage({ type: 'exit', code: -5, abort: String((e && e.message) || e) });
        }
      },
      noExitRuntime: true,
    };

    self.onerror = (e) => postMessage({ type: 'exit', code: -3, abort: String(e.message || e) });
    self.addEventListener('unhandledrejection', (e) => postMessage({ type: 'exit', code: -4, abort: String(e.reason) }));
    try {
      importScripts(d.jsUrl);
    } catch (e) {
      postMessage({ type: 'exit', code: -2, abort: String(e && e.message ? e.message : e) });
    }
    return;
  }

  if (!L || d.type !== 'input') return;

  if (d.kind === 'key') {
    const vk = d.vk & 255;
    const want = d.down ? 1 : 0;
    if (L.keys[vk] !== want) {
      L.keys[vk] = want;
      pushEvent(1, vk, want, 0, 0, 0);
      if (d.down && d.ch) pushEvent(3, d.ch, 0, 0, 0, 0);
    }
  } else if (d.kind === 'mouse') {
    if (d.x != null) { L.mouseX = d.x | 0; L.mouseY = d.y | 0; }
    if (d.inside != null) L.mouseIn = d.inside ? 1 : 0;
    if (d.button != null && d.button >= 0) L.mouse[d.button] = d.down ? 1 : 0;
    pushEvent(2, d.x | 0, d.y | 0, d.button == null ? -2 : d.button | 0, d.down ? 1 : 0, d.wheel | 0);
  } else if (d.kind === 'focus') {
    pushEvent(5, d.on ? 1 : 0, 0, 0, 0, 0);
  } else if (d.kind === 'close') {
    L.closed = true;
    pushEvent(6, 0, 0, 0, 0, 0);
  }
};
