// Bridge between the portable PA2D core and the browser.
//
// Every function here is implemented twice: on wasm it calls into the JS
// runtime (OffscreenCanvas / SharedArrayBuffer), on desktop it degrades to a
// no-op so the same sources still build natively for pixel-comparison tests.
#pragma once

#include <cstdint>

namespace pa2d {
namespace web {

// --- presentation -----------------------------------------------------
// Copies an RGBA frame into shared memory, notifies the page, then blocks
// until the frame has been painted (this is what gives us 60fps pacing and
// preserves PA2D's synchronous render() semantics).
void present(const uint8_t* rgba, int w, int h);

// Ask the page to resize its <canvas> and update the title.
void setCanvas(int w, int h, const char* title);

// --- lifecycle / input ------------------------------------------------
bool closed();
void waitEvents(int timeoutMs);
// Returns event type (0 = none). Fills type,x,y,button,key,wheel.
int pollEvent(int* out6);
bool keyDown(int vk);
bool mouseDown(int button);
int mouseX();
int mouseY();
bool mouseInCanvas();

// --- text -------------------------------------------------------------
// Rasterises one line of text to a white RGBA bitmap (malloc'd, caller frees).
bool textRaster(const char* utf8, const char* font, int px, int bold, int italic,
                int underline, int strike, float rotationDeg,
                uint8_t** out, int* outW, int* outH);
bool textMeasure(const char* utf8, const char* font, int px, int bold, int italic,
                 int* outW, int* outH);

// --- images -----------------------------------------------------------
// Looks up a decoded asset (image/png, image/jpeg, ...). malloc'd RGBA out.
bool imageGet(const char* path, uint8_t** out, int* outW, int* outH);

// --- diagnostics ------------------------------------------------------
// 在页面上打一条警告，用于让"Web 端不支持"可见，而不是静默失效。
// 调用方负责只报告一次（平台层内部按能力做了去重）。
void log(const char* msg);

} // namespace web
} // namespace pa2d