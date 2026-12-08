// [dsh] Loop 的 macOS 实现 —— Cocoa 真实窗口。
//
// 与 Linux 的 posix 后端不同：macOS 上用户期望看到窗口，所以这里用
// NSWindow + 自定义 NSView 做真正的显示与输入，而文字/图片/版本仍复用
// posix 那三个实现（FreeType / libpng / cpuid）。
//
// 输入映射：协议用的是 Windows 虚拟键码（VK_*），这里把 NSEvent 的
// keyCode / 字符映射过去，只覆盖常用键（方向键、空格、回车、Esc、字母数字）。
//
// 若当前进程没有可用的 WindowServer（例如某些无头环境），会打印一次警告并
// 退化为"只渲染不上屏"，而不是静默失效。
#include "../../../include/loop.h"
#include "../../../include/canvas.h"

#import <Cocoa/Cocoa.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace pa2d {

    // 视图与 Loop 共享的状态（用 void* 在 ObjC 侧持有）
    struct LoopState {
        int  width = 800;
        int  height = 600;
        bool closed = false;

        std::vector<uint8_t> rgba;      // 交给 CGImage 的像素缓冲

        double mouseX = 0.0;
        double mouseY = 0.0;
        bool   mouseInView = false;
        bool   mouseButtons[3] = { false, false, false };

        std::array<unsigned char, 256> curKeys{};
        std::array<unsigned char, 256> prevKeys{};
        std::array<unsigned char, 256> watched{};
    };

}

// ==================== 视图：负责绘制与事件 ====================

@interface PA2DContentView : NSView
@property (nonatomic, assign) pa2d::LoopState* state;
@property (nonatomic, assign) CGImageRef pa2dFrame;
@end

@implementation PA2DContentView

- (BOOL)isFlipped { return YES; }              // (0,0) 在左上角，与 PA2D 坐标系一致
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)isOpaque { return YES; }

- (void)drawRect:(NSRect)dirtyRect {
    if (!_pa2dFrame) return;
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    if (!ctx) return;
    // CGImage 的坐标原点在左下，视图是 flipped，这里显式翻转一次
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, 0, self.bounds.size.height);
    CGContextScaleCTM(ctx, 1.0, -1.0);
    CGContextDrawImage(ctx, CGRectMake(0, 0, self.bounds.size.width, self.bounds.size.height), _pa2dFrame);
    CGContextRestoreGState(ctx);
}

// ---- 键盘 ----

// NSEvent.keyCode → Windows 虚拟键码。只覆盖常用键，其余返回 0。
static int vkFromKeyCode(unsigned short code) {
    switch (code) {
    case 123: return 0x25;   // ←
    case 124: return 0x27;   // →
    case 125: return 0x28;   // ↓
    case 126: return 0x26;   // ↑
    case 49:  return 0x20;   // Space
    case 36:  return 0x0D;   // Return
    case 53:  return 0x1B;   // Esc
    case 48:  return 0x09;   // Tab
    case 51:  return 0x08;   // Backspace
    case 117: return 0x2E;   // Delete
    case 115: return 0x24;   // Home
    case 119: return 0x23;   // End
    case 116: return 0x21;   // PageUp
    case 121: return 0x22;   // PageDown
    default:  return 0;
    }
}

- (int)vkForEvent:(NSEvent*)event {
    int vk = vkFromKeyCode([event keyCode]);
    if (vk) return vk;

    // 字母与数字：用字符映射到 ASCII，正好等于 VK 码
    NSString* chars = [event charactersIgnoringModifiers];
    if ([chars length] > 0) {
        unichar c = [[chars uppercaseString] characterAtIndex:0];
        if (c >= 'A' && c <= 'Z') return (int)c;
        if (c >= '0' && c <= '9') return (int)c;
    }
    return 0;
}

- (void)keyDown:(NSEvent*)event {
    int vk = [self vkForEvent:event];
    if (vk > 0 && vk < 256) _state->curKeys[(size_t)vk] = 1;
}

- (void)keyUp:(NSEvent*)event {
    int vk = [self vkForEvent:event];
    if (vk > 0 && vk < 256) _state->curKeys[(size_t)vk] = 0;
}

// ---- 鼠标 ----

- (void)updateMouse:(NSEvent*)event {
    NSPoint p = [self convertPoint:[event locationInWindow] fromView:nil];
    _state->mouseX = p.x;
    _state->mouseY = p.y;
}

- (void)mouseMoved:(NSEvent*)event   { [self updateMouse:event]; }
- (void)mouseDragged:(NSEvent*)event { [self updateMouse:event]; }

- (void)mouseDown:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[0] = true;
}

- (void)mouseUp:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[0] = false;
}

- (void)rightMouseDown:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[1] = true;
}

- (void)rightMouseUp:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[1] = false;
}

- (void)otherMouseDown:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[2] = true;
}

- (void)otherMouseUp:(NSEvent*)event {
    [self updateMouse:event];
    _state->mouseButtons[2] = false;
}

- (void)mouseEntered:(NSEvent*)event {
    _state->mouseInView = true;
    [self updateMouse:event];
}

- (void)mouseExited:(NSEvent*)event {
    _state->mouseInView = false;
}

@end

// ==================== 窗口代理：关窗时置位 ====================

@interface PA2DWindowDelegate : NSObject <NSWindowDelegate>
@property (nonatomic, assign) pa2d::LoopState* state;
@end

@implementation PA2DWindowDelegate
- (void)windowWillClose:(NSNotification*)notification {
    (void)notification;
    if (_state) _state->closed = true;
}
@end

// ==================== Loop ====================

namespace pa2d {

    using LoopClock = std::chrono::steady_clock;

    struct Loop::Impl {
        LoopState state;
        int  targetFps = 0;
        float delta = 0.0f;
        LoopClock::time_point lastFrameStart;
        LoopClock::time_point nextFrameTime;

        PA2DContentView*  view = nil;
        NSWindow*         window = nil;
        PA2DWindowDelegate* delegate = nil;
        bool gui = false;              // 是否真的创建出了窗口
    };

    Loop::Loop(int width, int height, const char* title)
        : pImpl_(new Impl()) {
        pImpl_->state.width = width > 0 ? width : 800;
        pImpl_->state.height = height > 0 ? height : 600;
        pImpl_->lastFrameStart = LoopClock::now();
        pImpl_->nextFrameTime = LoopClock::now();

        @autoreleasepool {
            [NSApplication sharedApplication];
            [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

            NSRect rect = NSMakeRect(0, 0, pImpl_->state.width, pImpl_->state.height);
            NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                      NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;

            pImpl_->window = [[NSWindow alloc] initWithContentRect:rect
                                                         styleMask:style
                                                           backing:NSBackingStoreBuffered
                                                             defer:NO];
            if (!pImpl_->window) {
                std::fprintf(stderr, "[pa2d] 无法创建 NSWindow，Loop 退化为无窗口模式\n");
                return;
            }

            NSString* nsTitle = [NSString stringWithUTF8String:(title ? title : "PA2D")];
            [pImpl_->window setTitle:nsTitle ? nsTitle : @"PA2D"];
            [pImpl_->window setReleasedWhenClosed:NO];

            pImpl_->view = [[PA2DContentView alloc] initWithFrame:rect];
            pImpl_->view.state = &pImpl_->state;
            [pImpl_->window setContentView:pImpl_->view];
            [pImpl_->window makeFirstResponder:pImpl_->view];

            // 接收鼠标移动事件
            [pImpl_->window setAcceptsMouseMovedEvents:YES];

            pImpl_->delegate = [[PA2DWindowDelegate alloc] init];
            pImpl_->delegate.state = &pImpl_->state;
            [pImpl_->window setDelegate:pImpl_->delegate];

            [pImpl_->window center];
            [pImpl_->window makeKeyAndOrderFront:nil];
            [NSApp activateIgnoringOtherApps:YES];

            pImpl_->gui = true;
        }
    }

    Loop::~Loop() {
        @autoreleasepool {
            // 释放最后一帧的 CGImage（它引用 state.rgba）
            if (pImpl_->view.pa2dFrame) {
                CGImageRelease(pImpl_->view.pa2dFrame);
                pImpl_->view.pa2dFrame = nullptr;
            }
            if (pImpl_->window) {
                [pImpl_->window setDelegate:nil];
                [pImpl_->window close];
                pImpl_->window = nil;
            }
            pImpl_->view = nil;
            pImpl_->delegate = nil;
        }
        delete pImpl_;
    }

    bool Loop::next() {
        auto now = LoopClock::now();

        float dt = std::chrono::duration<float>(now - pImpl_->lastFrameStart).count();
        if (dt < 0.0f) dt = 0.0f;
        if (dt > 0.25f) dt = 0.25f;
        pImpl_->delta = dt;
        pImpl_->lastFrameStart = now;

        // 泵一次事件队列（不阻塞）
        @autoreleasepool {
            NSEvent* event = nil;
            while ((event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                               untilDate:[NSDate distantPast]
                                                  inMode:NSDefaultRunLoopMode
                                                 dequeue:YES]) != nil) {
                [NSApp sendEvent:event];
            }
        }

        // 按键状态由 keyDown/keyUp 事件直接维护，这里只推进边沿
        pImpl_->state.prevKeys = pImpl_->state.curKeys;

        if (pImpl_->targetFps > 0) {
            const auto budget = std::chrono::microseconds(1000000 / pImpl_->targetFps);
            pImpl_->nextFrameTime += budget;
            const auto t = LoopClock::now();
            if (t < pImpl_->nextFrameTime) {
                const auto remainMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(pImpl_->nextFrameTime - t).count();
                if (remainMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(remainMs));
            }
            else {
                pImpl_->nextFrameTime = t;
            }
        }

        return !pImpl_->state.closed;
    }

    void Loop::present(const Canvas& canvas) {
        if (!pImpl_->gui) return;      // 无窗口模式：什么也不做

        const Buffer& src = canvas.getBuffer();
        if (!src.isValid()) return;

        // 尺寸不一致时按左上角裁剪/留白，保证不越界
        const int w = pImpl_->state.width;
        const int h = pImpl_->state.height;

        // 先在新缓冲里画完，再释放上一帧的 CGImage、再把新缓冲挂上去。
        // 反过来做会让旧 CGImage 短暂指向已重新分配的内存。
        std::vector<uint8_t> next((size_t)w * h * 4, 255);

        const int copyW = (src.width < w) ? src.width : w;
        const int copyH = (src.height < h) ? src.height : h;
        for (int y = 0; y < copyH; ++y) {
            const Color* line = src.color + (size_t)y * src.width;
            uint8_t* dst = next.data() + (size_t)y * w * 4;
            for (int x = 0; x < copyW; ++x) {
                dst[x * 4 + 0] = line[x].r;
                dst[x * 4 + 1] = line[x].g;
                dst[x * 4 + 2] = line[x].b;
                dst[x * 4 + 3] = line[x].a;
            }
        }

        @autoreleasepool {
            // 先摘掉上一帧的 CGImage（它引用的是上一帧的缓冲），再换缓冲
            if (pImpl_->view.pa2dFrame) {
                CGImageRelease(pImpl_->view.pa2dFrame);
                pImpl_->view.pa2dFrame = nullptr;
            }
            pImpl_->state.rgba = std::move(next);

            CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
            CGDataProviderRef provider = CGDataProviderCreateWithData(
                nullptr, pImpl_->state.rgba.data(), pImpl_->state.rgba.size(), nullptr);
            CGImageRef img = CGImageCreate(
                (size_t)w, (size_t)h, 8, 32, (size_t)w * 4, cs,
                kCGImageAlphaLast | kCGBitmapByteOrderDefault,
                provider, nullptr, false, kCGRenderingIntentDefault);

            if (img) pImpl_->view.pa2dFrame = img;
            CGDataProviderRelease(provider);
            CGColorSpaceRelease(cs);

            [pImpl_->view setNeedsDisplay:YES];
            [pImpl_->view displayIfNeeded];
        }
    }

    void Loop::close() {
        pImpl_->state.closed = true;
        @autoreleasepool {
            if (pImpl_->window) [pImpl_->window close];
        }
    }

    void Loop::setFps(int fps) {
        pImpl_->targetFps = fps > 0 ? fps : 0;
        pImpl_->nextFrameTime = LoopClock::now();
    }

    int   Loop::fps() const { return pImpl_->targetFps; }
    float Loop::delta() const { return pImpl_->delta; }
    int   Loop::width() const { return pImpl_->state.width; }
    int   Loop::height() const { return pImpl_->state.height; }

    Input Loop::input() const {
        Input in;
        in.state_ = pImpl_;
        return in;
    }

    // ---- Input ----

    bool Input::keyDown(int vkCode) const {
        auto* st = const_cast<Loop::Impl*>(static_cast<const Loop::Impl*>(state_));
        if (!st || vkCode <= 0 || vkCode >= 256) return false;
        st->state.watched[(size_t)vkCode] = 1;
        return st->state.curKeys[(size_t)vkCode] != 0;
    }

    bool Input::keyPressed(int vkCode) const {
        auto* st = const_cast<Loop::Impl*>(static_cast<const Loop::Impl*>(state_));
        if (!st || vkCode <= 0 || vkCode >= 256) return false;
        st->state.watched[(size_t)vkCode] = 1;
        return st->state.curKeys[(size_t)vkCode] != 0 &&
               st->state.prevKeys[(size_t)vkCode] == 0;
    }

    bool Input::mouseDown(int button) const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        if (!st || button < 0 || button > 2) return false;
        return st->state.mouseButtons[button];
    }

    int Input::mouseX() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? (int)st->state.mouseX : 0;
    }

    int Input::mouseY() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? (int)st->state.mouseY : 0;
    }

    bool Input::mouseInView() const {
        const Loop::Impl* st = static_cast<const Loop::Impl*>(state_);
        return st ? st->state.mouseInView : false;
    }

} // namespace pa2d
