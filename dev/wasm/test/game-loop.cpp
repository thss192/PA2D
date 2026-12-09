// ============================================================================
// Loop 冒烟测试（game-loop）
//
// 最小可运行的 Loop 程序：只验证「推进一帧 -> 画 -> 上屏」这条链路在 Web 端
// 能连续跑，不涉及输入与游戏逻辑。页面见 web/site/_loop-test.html。
//
// 桌面端直接用 Loop 也能跑（会自动开窗口）。
// ============================================================================
#include <pa2d.h>

#include <cmath>
#include <cstdio>

using namespace pa2d;

int main() {
    const int W = 800;
    const int H = 600;

    Loop loop(W, H, "PA2D Loop");
    Canvas canvas(W, H, 0xFF0B0C10);

    float t = 0.0f;
    int frame = 0;

    while (loop.next()) {
        t += loop.delta();
        ++frame;

        canvas.clear(0xFF0B0C10);

        // 转动的圆环 + 呼吸的圆
        const float cx = W * 0.5f;
        const float cy = H * 0.5f;
        const float pulse = 0.5f + 0.5f * std::sin(t * 2.0f);

        canvas.circle(cx, cy, 90.0f + 18.0f * pulse, Style().fill(0xFF131A22));
        canvas.circle(cx, cy, 90.0f + 18.0f * pulse, Style().stroke(0xFFFF6EE7).width(4));

        const float a0 = t * 60.0f;
        canvas.sector(cx, cy, 150.0f, a0, a0 + 80.0f, Style().fill(0xFF22D3EE));
        canvas.sector(cx, cy, 150.0f, a0 + 180.0f, a0 + 260.0f, Style().fill(0xFFA78BFA));

        char line[128];
        std::snprintf(line, sizeof(line), "PA2D Loop    t = %.2fs    frame = %d",
            static_cast<double>(t), frame);
        canvas.text(24, 28, line, 18, 0xFFE5E7EB, FontStyle::Bold);
        canvas.text(24, 58, "Loop::next() / present() 连续出帧", 13, 0xFF6B7280);

        loop.present(canvas);
    }
    return 0;
}