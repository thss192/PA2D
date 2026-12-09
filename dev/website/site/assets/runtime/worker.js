// Worker-side runtime: hosts the wasm module, owns the shared-memory views,
// decodes assets and answers the EM_JS calls coming out of the C++ platform layer.

const EVENT_CAP = 512;
const OFF_CTRL = 0;      // 32 x int32
const OFF_KEYS = 128;    // 256 x uint8
const OFF_MOUSE = 384;   // 4 x int32
const OFF_EVENTS = 512;  // EVENT_CAP * 6 int32
const OFF_PIXELS = 16384;

let PA2D = null;

self.onmessage = async (ev) => {
  const data = ev.data;
  if (data.type !== 'init') return;

  const { jsUrl, wasmUrl, shm, assets } = data;

  const ctrl = new Int32Array(shm, OFF_CTRL, 32);
  const keys = new Uint8Array(shm, OFF_KEYS, 256);
  const mouse = new Int32Array(shm, OFF_MOUSE, 4);
  const events = new Int32Array(shm, OFF_EVENTS, EVENT_CAP * 6);
  const frame = new Uint8Array(shm, OFF_PIXELS);

  PA2D = {
    ctrl, keys, mouse, events, frame,
    eventCap: EVENT_CAP,
    evTail: 0,
    images: new Map(),
    measureCtx: new OffscreenCanvas(8, 8).getContext('2d'),
  };
  globalThis.PA2D = PA2D;

  const assets_ = assets || [];
  for (const item of assets_) {
    // 素材可以是字符串（站点自带），也可以是 {url,name}（用户上传的本地图片）。
    // 后者必须带 name：blob: URL 的 basename 是随机串，C++ 那边按文件名找不到。
    const url = typeof item === 'string' ? item : item.url;
    const name = typeof item === 'string' ? null : item.name;
    try {
      const res = await fetch(url);
      const blob = await res.blob();
      const bmp = await createImageBitmap(blob);
      const cv = new OffscreenCanvas(bmp.width, bmp.height);
      const cx = cv.getContext('2d');
      cx.drawImage(bmp, 0, 0);
      const rgba = cx.getImageData(0, 0, bmp.width, bmp.height).data;
      const entry = { w: bmp.width, h: bmp.height, data: new Uint8Array(rgba) };
      PA2D.images.set(url, entry);
      PA2D.images.set(url.split('/').pop(), entry);
      if (name) PA2D.images.set(name, entry);
    } catch (e) {
      console.warn('asset failed', url, e);
    }
  }

  self.Module = {
    locateFile: (path) => (path.endsWith('.wasm') ? wasmUrl : path),
    print: (t) => postMessage({ type: 'log', text: t }),
    printErr: (t) => postMessage({ type: 'err', text: t }),
    onExit: (code) => postMessage({ type: 'exit', code: code | 0 }),
    onAbort: (what) => postMessage({ type: 'exit', code: -1, abort: String(what) }),
    onRuntimeInitialized: () => {
      postMessage({ type: 'ready' });
      try {
        const rc = typeof Module._main === 'function' ? Module._main() : 0;
        postMessage({ type: 'exit', code: rc | 0 });
      } catch (e) {
        postMessage({ type: 'exit', code: -5, abort: String((e && e.message) || e) });
      }
    },
    noExitRuntime: true,
  };

  postMessage({ type: 'boot' });
  self.onerror = (e) => postMessage({ type: 'exit', code: -3, abort: String(e.message || e) });
  self.addEventListener('unhandledrejection', (e) => postMessage({ type: 'exit', code: -4, abort: String(e.reason) }));
  try {
    postMessage({ type: 'dbg', text: 'importing ' + jsUrl });
    importScripts(jsUrl);
    postMessage({ type: 'dbg', text: 'importScripts returned' });
  } catch (e) {
    postMessage({ type: 'exit', code: -2, abort: String(e && e.message ? e.message : e) });
  }
};
