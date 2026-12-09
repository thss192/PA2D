// [dsh] Loop：可移植的作图主循环（桌面实现）。
//
// 桌面端背后是一个真实的 Window（Win32 HWND + 消息线程），Loop 只做三件事：
// 按目标帧率节流、刷新输入边沿、把 Canvas 渲染到窗口。
// Web 端有另一份实现（pa2d/src/platform/web/loop.cpp），对外是同一套语义。
//
// 与其他实现文件一致：只 include 编译侧头文件，不 include 协议头 pa2d.h。
#include "../../../include/loop.h"
#include "../../../include/window.h"
#include "../../../include/canvas.h"

#include <array>
#include <chrono>
#include <thread>

// Windows 默认定时器精度 15.6 ms：sleep_until(16.6ms) 实际会睡到 ~31 ms，帧率直接
// 掉一半。Loop 存活期间把精度提到 1 ms，析构时恢复（游戏循环的常规做法）。
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>   // timeBeginPeriod / timeEndPeriod
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif

namespace pa2d {

    using LoopClock = std::chrono::steady_clock;

    struct Loop::Impl {
        explicit Impl(int w, int h, const char* title)
            : win(w, h, title),
              lastFrameStart(LoopClock::now()),
              nextFrameTime(LoopClock::now()) {}

        Window win;
        // 缓存构造时的尺寸：窗口一旦关闭，去问 Window 会拿到 0
        int  width = 800;
        int  height = 600;
        bool wantClose = false;
        int  targetFps = 0;
        float delta = 0.0f;

        LoopClock::time_point lastFrameStart;
        LoopClock::time_point nextFrameTime;   // 绝对调度时刻，避免误差累积

        // 只采样"被查询过"的按键：GetAsyncKeyState 约 3-4 微秒/次，
        // 全表 256 次约 0.9 ms/帧，只查 8 个键则降到 ~0.03 ms。
        std::array<unsigned char, 256> watched{};
        std::array<unsigned char, 256> curKeys{};
        std::array<unsigned char, 256> prevKeys{};
    };

    Loop::Loop(int width, int height, const char* title)
        : pImpl_(new Impl(width, height, title)) {
        timeBeginPeriod(1);
        pImpl_->width = width > 0 ? width : 800;
        pImpl_->height = height > 0 ? height : 600;
        pImpl_->win.show();
    }

    Loop::~Loop() {
        timeEndPeriod(1);
        delete pImpl_;
    }

    bool Loop::next() {
        const auto now = LoopClock::now();

        float dt = std::chrono::duration<float>(now - pImpl_->lastFrameStart).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;    // 拖窗口/断点后不要跳帧
        pImpl_->delta = dt;
        pImpl_->lastFrameStart = now;

        // 按键边沿：只刷新被查询过的键
        pImpl_->prevKeys = pImpl_->curKeys;
        for (int vk = 1; vk < 256; ++vk) {
            if (pImpl_->watched[(size_t)vk]) {
                pImpl_->curKeys[(size_t)vk] = pImpl_->win.isKeyPressed(vk) ? 1 : 0;
            }
        }

        // 节流：把绝对调度时刻推进一格，再睡到那一刻。
        // 用绝对时刻而不是"睡固定时长"，可以让偶尔超时的帧在后续帧里自动补回来。
        if (pImpl_->targetFps > 0) {
            const auto budget = std::chrono::microseconds(1000000 / pImpl_->targetFps);
            pImpl_->nextFrameTime += budget;
            const auto t = LoopClock::now();
            if (t < pImpl_->nextFrameTime) {
                std::this_thread::sleep_until(pImpl_->nextFrameTime);
            }
            else {
                pImpl_->nextFrameTime = t;   // 已经落后，重新对齐，避免连续爆冲
            }
        }

        return !pImpl_->wantClose && !pImpl_->win.isClosed();
    }

    void Loop::present(const Canvas& canvas) {
        pImpl_->win.render(canvas);
    }

    void Loop::close() {
        pImpl_->wantClose = true;
        pImpl_->win.close();
    }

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
        st->watched[(size_t)vkCode] = 1;          // 下一帧开始采样，供 keyPressed 用
        return st->win.isKeyPressed(vkCode);
    }

    bool Input::keyPressed(int vkCode) const {
        auto* st = const_cast<Loop::Impl*>(static_cast<const Loop::Impl*>(state_));
        if (!st || vkCode <= 0 || vkCode >= 256) return false;
        // 单独用 keyPressed 也必须采样该键，否则边沿永远是 false
        st->watched[(size_t)vkCode] = 1;
        return st->curKeys[(size_t)vkCode] != 0 && st->prevKeys[(size_t)vkCode] == 0;
    }

    bool Input::mouseDown(int button) const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? st->win.isMouseButtonPressed(button) : false;
    }

    int Input::mouseX() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? (int)st->win.getMousePosition().x : 0;
    }

    int Input::mouseY() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? (int)st->win.getMousePosition().y : 0;
    }

    bool Input::mouseInView() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? st->win.isMouseInWindow() : false;
    }

} // namespace pa2d
