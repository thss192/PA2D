// PA2D 示例：方向键移动的圆
//
// 直接按 F5 运行。Loop 在桌面端起一个窗口；同一份代码在 Web 端也能跑。

#include <pa2d.h>
using namespace pa2d;

int main() {
    Loop loop(800, 600, "PA2D Demo");
    Canvas canvas(800, 600);

    float x = 400.0f, y = 300.0f;
    int frames = 0;

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        // 方向键移动，每秒 300 像素
        if (in.keyDown(0x25)) x -= 300.0f * dt;   // VK_LEFT
        if (in.keyDown(0x27)) x += 300.0f * dt;   // VK_RIGHT
        if (in.keyDown(0x26)) y -= 300.0f * dt;   // VK_UP
        if (in.keyDown(0x28)) y += 300.0f * dt;   // VK_DOWN

        canvas.clear(White);
        canvas.text(24, 20, "方向键移动圆 · 关闭窗口退出", 18, DarkGray);

        canvas.circle(x, y, 42.0f, Red_fill + Black_stroke + 3_w);
        canvas.circle(x - 12, y - 10, 8.0f, White_fill);
        canvas.circle(x + 12, y - 10, 8.0f, White_fill);

        char buf[64];
        snprintf(buf, sizeof(buf), "第 %d 帧 · %.1f ms", ++frames, dt * 1000.0f);
        canvas.textCentered(400, 560, buf, 16, Gray);

        loop.present(canvas);
    }
    return 0;
}