// [dsh] Loop 的 POSIX（Linux）实现 —— 无窗口模式。
//
// 服务器和 CI 环境通常没有显示器，所以这里不做窗口：
//   - next()    只做帧率节流与计时，没有事件可处理
//   - present() 默认什么也不做；设置环境变量 PA2D_DUMP_FRAMES=<目录> 后
//               会把每帧写成 PPM（P6）文件，便于在无 GUI 环境下核对渲染结果
//   - Input     全部返回 false（没有输入设备）
//
// 想在这套环境下出图，直接用 Canvas 画完再自己保存，或者用上面的帧导出。
#include "../../../include/loop.h"
#include "../../../include/canvas.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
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

        int frameIndex = 0;
        std::string dumpDir;          // 非空时把每帧写成 PPM
    };

    Loop::Loop(int width, int height, const char* title)
        : pImpl_(new Impl()) {
        pImpl_->width = width > 0 ? width : 800;
        pImpl_->height = height > 0 ? height : 600;
        pImpl_->title = title ? title : "PA2D";
        pImpl_->lastFrameStart = LoopClock::now();
        pImpl_->nextFrameTime = LoopClock::now();

        if (const char* dir = std::getenv("PA2D_DUMP_FRAMES")) {
            pImpl_->dumpDir = dir;
        }
    }

    Loop::~Loop() { delete pImpl_; }

    bool Loop::next() {
        auto now = LoopClock::now();

        float dt = std::chrono::duration<float>(now - pImpl_->lastFrameStart).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;
        pImpl_->delta = dt;
        pImpl_->lastFrameStart = now;

        if (pImpl_->targetFps > 0) {
            const auto budget = std::chrono::microseconds(1000000 / pImpl_->targetFps);
            pImpl_->nextFrameTime += budget;
            const auto t = LoopClock::now();
            if (t < pImpl_->nextFrameTime) {
                std::this_thread::sleep_until(pImpl_->nextFrameTime);
            }
            else {
                pImpl_->nextFrameTime = t;
            }
        }

        return !pImpl_->closed;
    }

    void Loop::present(const Canvas& canvas) {
        if (pImpl_->dumpDir.empty()) return;      // 无窗口：默认什么也不做

        const Buffer& src = canvas.getBuffer();
        if (!src.isValid()) return;

        char path[1024];
        std::snprintf(path, sizeof(path), "%s/frame-%04d.ppm",
                      pImpl_->dumpDir.c_str(), pImpl_->frameIndex++);

        FILE* f = std::fopen(path, "wb");
        if (!f) return;
        std::fprintf(f, "P6\n%d %d\n255\n", src.width, src.height);
        std::vector<unsigned char> row((size_t)src.width * 3);
        for (int y = 0; y < src.height; ++y) {
            const Color* line = src.color + (size_t)y * src.width;
            for (int x = 0; x < src.width; ++x) {
                row[(size_t)x * 3 + 0] = line[x].r;
                row[(size_t)x * 3 + 1] = line[x].g;
                row[(size_t)x * 3 + 2] = line[x].b;
            }
            std::fwrite(row.data(), 1, row.size(), f);
        }
        std::fclose(f);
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

    // ---- Input：无输入设备 ----

    bool Input::keyDown(int) const { return false; }
    bool Input::keyPressed(int) const { return false; }
    bool Input::mouseDown(int) const { return false; }
    int  Input::mouseX() const { return 0; }
    int  Input::mouseY() const { return 0; }
    bool Input::mouseInView() const { return false; }

} // namespace pa2d