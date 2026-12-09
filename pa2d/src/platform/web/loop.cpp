// [dsh] Loop 的 Web 实现。
//
// 浏览器里没有窗口系统：页面持有 <canvas>，帧通过 SharedArrayBuffer 交给主线程
// （或 legacy 模式用 postMessage）。Loop 在这里只做四件事：
//   1) 向页面申报画布尺寸与标题
//   2) 每帧处理 resize / close 事件
//   3) 采样被查询过的按键，算出边沿
//   4) 把 Canvas 转成 RGBA 交给运行时上屏
//
// 与桌面实现的语义一致：next() 节流并返回"是否继续"，present() 上屏，
// delta() 是距上一帧的秒数。帧率上限受页面刷新率约束（通常 60Hz）。
#include "loop.h"
#include "canvas.h"
#include "web_abi.h"
#include "frame_convert.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace pa2d {

    using LoopClock = std::chrono::steady_clock;

    struct Loop::Impl {
        int  width = 800;
        int  height = 600;
        std::string title = "PA2D";
        bool closed = false;
        int  targetFps = 0;
        float delta = 0.0f;

        LoopClock::time_point lastFrameStart;
        LoopClock::time_point nextFrameTime;

        // 与桌面实现一致：只采样被查询过的按键
        std::array<unsigned char, 256> watched{};
        std::array<unsigned char, 256> curKeys{};
        std::array<unsigned char, 256> prevKeys{};

        std::vector<uint8_t> rgba;
    };

    Loop::Loop(int width, int height, const char* title)
        : pImpl_(new Impl()) {
        pImpl_->width = width > 0 ? width : 800;
        pImpl_->height = height > 0 ? height : 600;
        pImpl_->title = title ? title : "PA2D";
        pImpl_->lastFrameStart = LoopClock::now();
        pImpl_->nextFrameTime = LoopClock::now();
        web::setCanvas(pImpl_->width, pImpl_->height, pImpl_->title.c_str());
    }

    Loop::~Loop() { delete pImpl_; }

    bool Loop::next() {
        auto now = LoopClock::now();
        float dt = std::chrono::duration<float>(now - pImpl_->lastFrameStart).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;
        pImpl_->delta = dt;
        pImpl_->lastFrameStart = now;

        // 事件：Loop 没有回调，所以只消化 resize 与 close，其余（键鼠）靠轮询
        int ev[6];
        while (web::pollEvent(ev) != 0) {
            if (ev[0] == 4) {                      // resize
                if (ev[1] > 0) pImpl_->width = ev[1];
                if (ev[2] > 0) pImpl_->height = ev[2];
            }
            else if (ev[0] == 6) {                 // close
                pImpl_->closed = true;
            }
        }

        // 按键边沿：只刷新被查询过的键
        pImpl_->prevKeys = pImpl_->curKeys;
        for (int vk = 1; vk < 256; ++vk) {
            if (pImpl_->watched[(size_t)vk]) {
                pImpl_->curKeys[(size_t)vk] = web::keyDown(vk) ? 1 : 0;
            }
        }

        // 节流：SAB 模式下 present() 本身会等页面画完（天然 60fps），
        // 设定更低的目标帧率时才需要在这里补等待。
        if (pImpl_->targetFps > 0) {
            const auto budget = std::chrono::microseconds(1000000 / pImpl_->targetFps);
            pImpl_->nextFrameTime += budget;
            const auto t = LoopClock::now();
            if (t < pImpl_->nextFrameTime) {
                const auto remainMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(pImpl_->nextFrameTime - t).count();
                // 容差：present() 本身已和页面同步，剩余不足 3ms 就别再等，
                // 否则节流会和页面 rAF 互相打架，帧率反而掉到 55 左右。
                if (remainMs > 3) web::waitEvents((int)remainMs);
            }
            else {
                pImpl_->nextFrameTime = t;         // 已落后，重新对齐
            }
        }

        return !pImpl_->closed && !web::closed();
    }

    void Loop::present(const Canvas& canvas) {
        const Buffer& src = canvas.getBuffer();
        const int w = pImpl_->width;
        const int h = pImpl_->height;
        if (w <= 0 || h <= 0) return;

#ifdef PA2D_PIXEL_RGBA
        // 画布内存序本来就是 RGBA（见 pa2d.h 里的说明），
        // 尺寸也对得上时直接交出去，省掉整趟通道交换。
        if (src.width == w && src.height == h) {
            web::present(reinterpret_cast<const uint8_t*>(src.color), w, h);
            return;
        }
#endif

        pImpl_->rgba.resize((size_t)w * (size_t)h * 4);

        if (src.width == w && src.height == h) {
            // 常见路径：一次 SIMD 转换，无中间缓冲
            web::bgraToRgba(reinterpret_cast<const uint32_t*>(src.color),
                            pImpl_->rgba.data(), (size_t)w * (size_t)h);
        }
        else {
            // 尺寸不一致：居中放置，超出裁剪，空白填不透明黑
            std::fill(pImpl_->rgba.begin(), pImpl_->rgba.end(), (uint8_t)0);
            for (size_t i = 3; i < pImpl_->rgba.size(); i += 4) pImpl_->rgba[i] = 255;
            const int ox = (w - src.width) / 2;
            const int oy = (h - src.height) / 2;
            for (int y = 0; y < src.height; ++y) {
                const int ty = oy + y;
                if (ty < 0 || ty >= h) continue;
                for (int x = 0; x < src.width; ++x) {
                    const int tx = ox + x;
                    if (tx < 0 || tx >= w) continue;
                    // 用具名字段而不是移位，这样与像素内存序无关
                    const Color c = src.color[(size_t)y * src.width + x];
                    uint8_t* p = pImpl_->rgba.data() + ((size_t)ty * w + tx) * 4;
                    p[0] = c.r;
                    p[1] = c.g;
                    p[2] = c.b;
                    p[3] = c.a;
                }
            }
        }

        web::present(pImpl_->rgba.data(), w, h);
    }

    void Loop::close() { pImpl_->closed = true; }

    void Loop::setFps(int fps) {
        pImpl_->targetFps = fps > 0 ? fps : 0;
        pImpl_->nextFrameTime = LoopClock::now();
    }

    int   Loop::fps() const { return pImpl_->targetFps; }
    float Loop::delta() const { return pImpl_->delta; }
    int   Loop::width() const { return pImpl_->width; }
    int   Loop::height() const { return pImpl_->height; }

    Input Loop::input() const {
        Input in;
        in.state_ = pImpl_;
        return in;
    }

    // ---- Input ----

    bool Input::keyDown(int vkCode) const {
        auto* st = const_cast<Loop::Impl*>(static_cast<const Loop::Impl*>(state_));
        if (!st || vkCode <= 0 || vkCode >= 256) return false;
        st->watched[(size_t)vkCode] = 1;
        return web::keyDown(vkCode);
    }

    bool Input::keyPressed(int vkCode) const {
        auto* st = const_cast<Loop::Impl*>(static_cast<const Loop::Impl*>(state_));
        if (!st || vkCode <= 0 || vkCode >= 256) return false;
        // 单独用 keyPressed 也必须采样该键，否则边沿永远是 false
        st->watched[(size_t)vkCode] = 1;
        return st->curKeys[(size_t)vkCode] != 0 && st->prevKeys[(size_t)vkCode] == 0;
    }

    bool Input::mouseDown(int button) const {
        return web::mouseDown(button);
    }

    int Input::mouseX() const { return web::mouseX(); }
    int Input::mouseY() const { return web::mouseY(); }

    bool Input::mouseInView() const { return web::mouseInCanvas(); }

} // namespace pa2d