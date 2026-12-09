#include "web_abi.h"

#ifdef __EMSCRIPTEN__

#include <emscripten.h>

// =====================================================================
// Presentation: copy -> shared memory -> paint -> pace
// =====================================================================
EM_JS(void, pa2d_js_present, (const unsigned char* data, int w, int h), {
    const L = globalThis.PA2D_LEGACY;
    if (L) {
        // 无共享内存模式：拷一份像素通过 postMessage 发给页面
        const copy = HEAPU8.slice(data, data + w * h * 4);
        globalThis.postMessage({ type: 'frame', w: w, h: h, buf: copy.buffer }, [copy.buffer]);
        return;
    }
    const S = globalThis.PA2D;
    if (!S) return;
    const ctrl = S.ctrl;
    const bytes = w * h * 4;
    if (bytes > S.frame.length) return;         // larger than the shm window
    S.frame.set(HEAPU8.subarray(data, data + bytes));
    Atomics.store(ctrl, 1, w);
    Atomics.store(ctrl, 2, h);
    const seq = Atomics.add(ctrl, 3, 1) + 1;
    Atomics.notify(ctrl, 3);
    // Pace the producer: wait until the page has painted this frame.
    const t0 = Date.now();
    while (Atomics.load(ctrl, 4) < seq) {
        Atomics.wait(ctrl, 4, Atomics.load(ctrl, 4), 50);
        if (Date.now() - t0 > 500) break;       // page hidden / no rAF
    }
});

EM_JS(void, pa2d_js_set_canvas, (int w, int h, const char* title), {
    globalThis.postMessage({ type: 'canvas', w: w, h: h, title: title ? UTF8ToString(title) : '' });
});

EM_JS(int, pa2d_js_closed, (void), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.closed ? 1 : 0;
    const S = globalThis.PA2D;
    return S ? Atomics.load(S.ctrl, 5) : 1;
});

EM_JS(void, pa2d_js_wait, (int ms), {
    const S = globalThis.PA2D;
    if (!S) return;
    Atomics.wait(S.ctrl, 10, Atomics.load(S.ctrl, 10), ms);
});

EM_JS(int, pa2d_js_poll_event, (int* out), {
    const L = globalThis.PA2D_LEGACY;
    if (L) {
        const e = L.events.shift();
        if (!e) return 0;
        const o = out >> 2;
        HEAP32[o + 0] = e[0]; HEAP32[o + 1] = e[1]; HEAP32[o + 2] = e[2];
        HEAP32[o + 3] = e[3]; HEAP32[o + 4] = e[4]; HEAP32[o + 5] = e[5];
        return e[0];
    }
    const S = globalThis.PA2D;
    if (!S) return 0;
    const head = Atomics.load(S.ctrl, 6);
    if (S.evTail === head) return 0;
    const base = (S.evTail % S.eventCap) * 6;
    const o = out >> 2;
    HEAP32[o + 0] = S.events[base + 0];
    HEAP32[o + 1] = S.events[base + 1];
    HEAP32[o + 2] = S.events[base + 2];
    HEAP32[o + 3] = S.events[base + 3];
    HEAP32[o + 4] = S.events[base + 4];
    HEAP32[o + 5] = S.events[base + 5];
    S.evTail++;
    return S.events[base + 0];
});

EM_JS(int, pa2d_js_key_down, (int vk), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.keys[vk & 255] ? 1 : 0;
    const S = globalThis.PA2D;
    return S ? S.keys[vk & 255] : 0;
});

EM_JS(int, pa2d_js_mouse_down, (int button), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.mouse[button] ? 1 : 0;
    const S = globalThis.PA2D;
    return S ? S.mouse[button] : 0;
});

EM_JS(int, pa2d_js_mouse_x, (void), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.mouseX | 0;
    const S = globalThis.PA2D;
    return S ? Atomics.load(S.ctrl, 13) : 0;
});

EM_JS(int, pa2d_js_mouse_y, (void), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.mouseY | 0;
    const S = globalThis.PA2D;
    return S ? Atomics.load(S.ctrl, 14) : 0;
});

EM_JS(int, pa2d_js_mouse_in, (void), {
    const L = globalThis.PA2D_LEGACY;
    if (L) return L.mouseIn ? 1 : 0;
    const S = globalThis.PA2D;
    return S ? Atomics.load(S.ctrl, 15) : 0;
});

// =====================================================================
// Text via OffscreenCanvas (real fonts, CJK, italic, underline, rotation)
// =====================================================================
EM_JS(int, pa2d_js_text_raster,
      (const char* s, const char* font, int px, int bold, int italic,
       int underline, int strike, float rot, int* dims), {
    const S = globalThis.PA2D;
    if (!S) return 0;
    const text = UTF8ToString(s);
    const fam = UTF8ToString(font) || 'sans-serif';
    const style = (italic ? 'italic ' : '') + (bold ? 'bold ' : '');
    const spec = style + px + 'px ' + fam + ', "Microsoft YaHei", "PingFang SC", sans-serif';
    const m = S.measureCtx;
    m.font = spec;
    const met = m.measureText(text);
    const asc = Math.ceil(met.actualBoundingBoxAscent || px * 0.82);
    const desc = Math.ceil(met.actualBoundingBoxDescent || px * 0.22);
    const w = Math.max(1, Math.ceil(met.width) + 2);
    const h = Math.max(1, asc + desc + 2);

    const cv = new OffscreenCanvas(w, h);
    const ctx = cv.getContext('2d');
    ctx.font = spec;
    ctx.textBaseline = 'alphabetic';
    ctx.fillStyle = '#ffffff';
    ctx.translate(w / 2, h / 2);
    if (rot) ctx.rotate(rot * Math.PI / 180.0);
    ctx.fillText(text, -w / 2 + 1, -h / 2 + asc + 1);
    if (underline) ctx.fillRect(-w / 2 + 1, -h / 2 + asc + 2, met.width, 1);
    if (strike)    ctx.fillRect(-w / 2 + 1, -h / 2 + asc - px * 0.3, met.width, 1);

    const img = ctx.getImageData(0, 0, w, h).data;
    const ptr = _malloc(w * h * 4);
    HEAPU8.set(img, ptr);
    const d = dims >> 2;
    HEAP32[d + 0] = w;
    HEAP32[d + 1] = h;
    return ptr;
});

EM_JS(int, pa2d_js_text_measure, (const char* s, const char* font, int px, int bold, int italic, int* dims), {
    const S = globalThis.PA2D;
    if (!S) return 0;
    const text = UTF8ToString(s);
    const fam = UTF8ToString(font) || 'sans-serif';
    const style = (italic ? 'italic ' : '') + (bold ? 'bold ' : '');
    const spec = style + px + 'px ' + fam + ', "Microsoft YaHei", "PingFang SC", sans-serif';
    const m = S.measureCtx;
    m.font = spec;
    const met = m.measureText(text);
    const asc = Math.ceil(met.actualBoundingBoxAscent || px * 0.82);
    const desc = Math.ceil(met.actualBoundingBoxDescent || px * 0.22);
    const d = dims >> 2;
    HEAP32[d + 0] = Math.max(1, Math.ceil(met.width) + 2);
    HEAP32[d + 1] = Math.max(1, asc + desc + 2);
    return 1;
});

// =====================================================================
// Images: decoded by the page, cached in the worker
// =====================================================================
EM_JS(int, pa2d_js_image_get, (const char* path, int* dims), {
    const S = globalThis.PA2D;
    if (!S) return 0;
    const p = UTF8ToString(path);
    const img = S.images.get(p) || S.images.get(p.split(/[\\/]/).pop());
    if (!img) return 0;
    const bytes = img.w * img.h * 4;
    const ptr = _malloc(bytes);
    HEAPU8.set(img.data, ptr);
    const d = dims >> 2;
    HEAP32[d + 0] = img.w;
    HEAP32[d + 1] = img.h;
    return ptr;
});

namespace pa2d {
namespace web {

void present(const uint8_t* rgba, int w, int h) {
    pa2d_js_present(rgba, w, h);
#ifdef PA2D_LEGACY
    // 没有共享内存可用：靠 asyncify 让出 worker 事件循环，页面才有机会收帧/送输入
    emscripten_sleep(16);
#endif
}
void setCanvas(int w, int h, const char* title) { pa2d_js_set_canvas(w, h, title); }
bool closed() { return pa2d_js_closed() != 0; }
void waitEvents(int ms) {
#ifdef PA2D_LEGACY
    emscripten_sleep(ms);
#else
    pa2d_js_wait(ms);
#endif
}
int pollEvent(int* out6) { return pa2d_js_poll_event(out6); }
bool keyDown(int vk) { return pa2d_js_key_down(vk) != 0; }
bool mouseDown(int button) { return pa2d_js_mouse_down(button) != 0; }
int mouseX() { return pa2d_js_mouse_x(); }
int mouseY() { return pa2d_js_mouse_y(); }
bool mouseInCanvas() { return pa2d_js_mouse_in() != 0; }

bool textRaster(const char* utf8, const char* font, int px, int bold, int italic,
                int underline, int strike, float rotationDeg,
                uint8_t** out, int* outW, int* outH) {
    int dims[2] = { 0, 0 };
    int ptr = pa2d_js_text_raster(utf8, font, px, bold, italic, underline, strike, rotationDeg, dims);
    if (!ptr) return false;
    *out = reinterpret_cast<uint8_t*>(ptr);
    *outW = dims[0];
    *outH = dims[1];
    return true;
}

bool textMeasure(const char* utf8, const char* font, int px, int bold, int italic, int* outW, int* outH) {
    int dims[2] = { 0, 0 };
    if (!pa2d_js_text_measure(utf8, font, px, bold, italic, dims)) return false;
    *outW = dims[0];
    *outH = dims[1];
    return true;
}

bool imageGet(const char* path, uint8_t** out, int* outW, int* outH) {
    int dims[2] = { 0, 0 };
    int ptr = pa2d_js_image_get(path, dims);
    if (!ptr) return false;
    *out = reinterpret_cast<uint8_t*>(ptr);
    *outW = dims[0];
    *outH = dims[1];
    return true;
}

// =====================================================================
// Diagnostics
// =====================================================================
EM_JS(void, pa2d_js_log, (const char* msg), {
    try {
        const text = msg ? UTF8ToString(msg) : '';
        (globalThis.console || console).warn('[pa2d] ' + text);
    } catch (e) {}
});

void log(const char* msg) { if (msg) pa2d_js_log(msg); }

} // namespace web
} // namespace pa2d

#else // -----------------------------------------------------------------
// Native build: no browser, no window. Used only for pixel-diff tests.

namespace pa2d {
namespace web {

void present(const uint8_t*, int, int) {}
void setCanvas(int, int, const char*) {}
bool closed() { return true; }
void waitEvents(int) {}
int pollEvent(int*) { return 0; }
bool keyDown(int) { return false; }
bool mouseDown(int) { return false; }
int mouseX() { return 0; }
int mouseY() { return 0; }
bool mouseInCanvas() { return false; }
bool textRaster(const char*, const char*, int, int, int, int, int, float, uint8_t**, int*, int*) { return false; }
bool textMeasure(const char*, const char*, int, int, int, int*, int*) { return false; }
bool imageGet(const char*, uint8_t**, int*, int*) { return false; }
void log(const char*) {}

} // namespace web
} // namespace pa2d

#endif