// ============================================================================
// 万花筒（Kaleidoscope）
//
// 一个纯 PA2D 的实时动画：镜像对称的花形图案随时间转动。
// 顺带验证了几条链路：sector 的抗锯齿、三种混合模式、drawRotated、文字 HUD。
//
// 键盘：
//   ← →        镜像份数 4 ~ 24
//   ↑ ↓        转速
//   A / D      半径
//   W / S      叠加透明度
//   1 2 3      混合模式：加色 / 透明 / 滤色
//   空格       暂停
// ============================================================================
#include <pa2d.h>

#include <cmath>
#include <cstdio>

using namespace pa2d;

namespace {

    const int W = 960;
    const int H = 600;
    const float PI2 = 6.28318530718f;

    // 简易 HSV -> ARGB（只做色相循环，够用了）
    unsigned int hsv(float h, float s, float v) {
        h = std::fmod(h, 1.0f);
        if (h < 0.0f) h += 1.0f;
        const float c = v * s;
        const float x = c * (1.0f - std::fabs(std::fmod(h * 6.0f, 2.0f) - 1.0f));
        const float m = v - c;
        float r = 0, g = 0, b = 0;
        const int seg = static_cast<int>(h * 6.0f) % 6;
        switch (seg) {
        case 0: r = c; g = x; break;
        case 1: r = x; g = c; break;
        case 2: g = c; b = x; break;
        case 3: g = x; b = c; break;
        case 4: r = x; b = c; break;
        default: r = c; b = x; break;
        }
        const unsigned int R = static_cast<unsigned int>((r + m) * 255.0f);
        const unsigned int G = static_cast<unsigned int>((g + m) * 255.0f);
        const unsigned int B = static_cast<unsigned int>((b + m) * 255.0f);
        return (0xFFu << 24) | (R << 16) | (G << 8) | B;
    }

} // namespace

int main() {
    Loop loop(W, H, "Kaleidoscope");
    Canvas canvas(W, H, 0xFF05060A);
    Canvas layer(W, H, 0x00000000);      // 图案先画在这里，再按混合模式合成

    int   copies = 12;
    float radius = 195.0f;
    int   alpha = 55;                    // 10 ~ 140
    float speed = 1.0f;                  // 0 ~ 3
    int   mode = 0;                      // 0 加色 / 1 透明 / 2 滤色
    bool  paused = false;
    float t = 0.0f;

    char hud[160] = { 0 };

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(37)) copies = (copies > 4) ? copies - 1 : 4;          // ←
        if (in.keyPressed(39)) copies = (copies < 24) ? copies + 1 : 24;        // →
        if (in.keyPressed(38) || in.keyDown(38)) speed = std::min(3.0f, speed + loop.delta() * 1.2f);
        if (in.keyPressed(40) || in.keyDown(40)) speed = std::max(0.0f, speed - loop.delta() * 1.2f);
        if (in.keyDown(65)) radius = std::max(80.0f, radius - loop.delta() * 140.0f);
        if (in.keyDown(68)) radius = std::min(320.0f, radius + loop.delta() * 140.0f);
        if (in.keyDown(87)) alpha = std::max(10, alpha - static_cast<int>(loop.delta() * 120.0f));
        if (in.keyDown(83)) alpha = std::min(140, alpha + static_cast<int>(loop.delta() * 120.0f));
        if (in.keyPressed(49)) mode = 0;
        if (in.keyPressed(50)) mode = 1;
        if (in.keyPressed(51)) mode = 2;
        if (in.keyPressed(32)) paused = !paused;

        if (!paused) t += loop.delta() * speed;

        const float cx = W * 0.5f;
        const float cy = H * 0.5f;

        layer.clear(0x00000000);

        // --- 外环：用 sector 画一圈扇形花瓣（顺便展示抗锯齿）---
        const int petals = copies;
        for (int i = 0; i < petals; ++i) {
            const float a0 = (360.0f / petals) * i + t * 24.0f;
            const float a1 = a0 + (360.0f / petals) * 0.62f;
            const float rr = radius * (1.15f + 0.12f * std::sin(t * 1.7f + i * 0.4f));
            const unsigned int col = hsv(i / static_cast<float>(petals) + t * 0.05f, 0.72f, 0.95f);
            layer.sector(cx, cy, rr, a0, a1, Style().fill(col));
        }

        // --- 内圈：镜像对称的点阵 ---
        const int rings = 3;
        for (int ring = 0; ring < rings; ++ring) {
            const float rr = radius * (0.28f + 0.26f * ring);
            const float spin = t * (0.6f + ring * 0.35f) * (ring % 2 ? -1.0f : 1.0f);
            for (int i = 0; i < copies; ++i) {
                const float base = (PI2 / copies) * i + spin;
                for (int m = 0; m < 2; ++m) {                    // 镜像两半
                    const float ang = m ? -base : base;
                    const float x = cx + rr * std::cos(ang);
                    const float y = cy + rr * std::sin(ang);
                    const float pulse = 0.5f + 0.5f * std::sin(t * 2.4f + i * 0.45f + ring);
                    const float sz = 6.0f + 14.0f * pulse;
                    const unsigned int col = hsv(i / static_cast<float>(copies) + t * 0.08f + ring * 0.12f, 0.55f, 1.0f);
                    layer.circle(x, y, sz, Style().fill(col));
                }
            }
        }

        // --- 中心 ---
        layer.circle(cx, cy, radius * 0.14f * (1.0f + 0.15f * std::sin(t * 3.0f)),
            Style().fill(hsv(t * 0.12f, 0.35f, 1.0f)));

        // --- 合成 ---
        canvas.clear(0xFF05060A);
        const int a = alpha * 255 / 140;
        switch (mode) {
        case 0: canvas.addBlend(layer, 0, 0); break;
        case 1: canvas.alphaBlend(layer, 0, 0, a); break;
        default: canvas.screenBlend(layer, 0, 0); break;
        }

        // --- HUD ---
        static const char* kModeName[] = { "add", "alpha", "screen" };
        std::snprintf(hud, sizeof(hud),
            "份数 %d   半径 %.0f   透明度 %d   转速 %.2f   模式 %s%s",
            copies, radius, alpha, speed, kModeName[mode], paused ? "   [暂停]" : "");
        canvas.text(18, 16, "Kaleidoscope", 20, 0xFFE5E7EB, FontStyle::Bold);
        canvas.text(18, 44, hud, 13, 0xFF9CA3AF);
        canvas.text(18, H - 26, "← → 份数   ↑ ↓ 转速   A/D 半径   W/S 透明度   1/2/3 模式   空格 暂停",
            12, 0xFF4B5563);

        loop.present(canvas);
    }
    return 0;
}