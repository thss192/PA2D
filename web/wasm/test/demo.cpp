// End-to-end demo: real PA2D drawing + text + window loop inside the browser.
#include <pa2d.h>
#include <cmath>
#include <cstdio>

using namespace pa2d;

int main() {
    const int W = 800, H = 600;
    Window win(W, H, "Prism");
    Canvas canvas(W, H, 0xFF0B0C10);

    float mx = W / 2.0f, my = H / 2.0f;
    win.onMouse([&](const MouseEvent& e) {
        if (e.button == -2 || e.button == 0 || e.button == 1) { mx = (float)e.x; my = (float)e.y; }
    });
    win.onKey([](const KeyEvent& e) {
        std::printf("key %d %s\n", e.key, e.pressed ? "down" : "up");
    });

    win.show();

    for (int frame = 0; !win.isClosed(); ++frame) {
        canvas.clear(0xFF0B0C10);
        const float t = frame * 0.03f;

        for (int i = 0; i < 6; ++i) {
            float r = 60.0f + i * 38.0f + 8.0f * std::sin(t + i * 0.7f);
            canvas.circle(W / 2.0f, H / 2.0f, r, Style().stroke(0x33FFFFFF).width(2));
        }
        for (int i = 0; i < 12; ++i) {
            float a = t + i * 0.5236f;
            float rr = 150.0f + 22.0f * std::sin(t * 1.3f + i);
            float x = W / 2.0f + std::cos(a) * rr;
            float y = H / 2.0f + std::sin(a) * rr;
            canvas.circle(x, y, 6.0f + 3.0f * std::sin(t * 2.0f + i), 0xCC6EE7F9_fill + 1_w);
        }
        canvas.circle(mx, my, 30.0f, Style().stroke(0xCCFBBF24).width(2));

        canvas.text(28, 22, "PrismArch / PA2D", 30, 0xFFF3F4F6, FontStyle::Bold);
        canvas.text(28, 64, "真实光栅核心 · 运行在浏览器里", 16, 0xFF9CA3AF);
        canvas.text(28, H - 40, "移动鼠标 · 点击画布后可用键盘", 14, 0xFF6B7280);

        char buf[64];
        std::snprintf(buf, sizeof buf, "frame %d", frame);
        canvas.text(W - 150, 24, buf, 14, 0xFF6B7280);

        win.render(canvas);
    }
    return 0;
}