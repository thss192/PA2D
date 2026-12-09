// 图集（sprite sheet）播放的小工具
//
// PA2D 的绘制原语是「整块 Buffer」，没有「贴图集里的一块」这种操作。
// 这层薄封装补上这件事：从图集里切一块，按整数倍缩放贴到画布上。
//
// 只做最近邻缩放和最简单的 source-over —— 够用、行为可预测，
// 而且代码短到能一眼看完，适合当教学材料。要更好的画质就换双线性，
// 那是另一个话题。
#pragma once

#include <pa2d.h>
#include <cstddef>
#include <cstdint>

namespace demo {

// 把图集里 (sx, sy) 起、大小 (sw, sh) 的一块，按整数倍 scale 贴到画布 (dx, dy)。
// 超出画布的部分自动裁掉，所以不用自己算边界。
inline void blitFrame(pa2d::Canvas& canvas, const pa2d::Buffer& sheet,
                      int sx, int sy, int sw, int sh,
                      int dx, int dy, int scale) {
    if (scale < 1) scale = 1;
    pa2d::Buffer& dst = canvas.getBuffer();

    for (int y = 0; y < sh * scale; ++y) {
        const int ty = dy + y;
        if (ty < 0 || ty >= dst.height) continue;

        const int syy = sy + y / scale;
        if (syy < 0 || syy >= sheet.height) continue;

        for (int x = 0; x < sw * scale; ++x) {
            const int tx = dx + x;
            if (tx < 0 || tx >= dst.width) continue;

            const int sxx = sx + x / scale;
            if (sxx < 0 || sxx >= sheet.width) continue;

            const pa2d::Color s = sheet.color[(std::size_t)syy * sheet.width + sxx];
            if (s.a == 0) continue;                 // 全透明：不动底下的像素

            pa2d::Color& d = dst.color[(std::size_t)ty * dst.width + tx];
            if (s.a == 255) { d = s; continue; }    // 不透明：直接覆盖

            // 半透明：source-over。用字段名而不是移位，这样与像素内存序无关。
            const int a = s.a;
            const int inv = 255 - a;
            d.r = (std::uint8_t)((s.r * a + d.r * inv) / 255);
            d.g = (std::uint8_t)((s.g * a + d.g * inv) / 255);
            d.b = (std::uint8_t)((s.b * a + d.b * inv) / 255);
            d.a = 255;
        }
    }
}

// 逐帧播放：只管「现在该显示第几帧」，不负责贴图。
// 把时间推进和取帧分开，是为了暂停/变速时不用碰贴图逻辑。
struct Animation {
    int frames = 4;        // 一共几帧
    float fps = 8.0f;      // 每秒几帧
    float time = 0.0f;     // 已经播放了多久

    void update(float dt) { time += dt; }

    int frame() const {
        if (frames <= 0) return 0;
        const int f = (int)(time * fps);
        return ((f % frames) + frames) % frames;   // 负数也能兜住
    }

    void reset() { time = 0.0f; }
};

// 横向排列的图集：每帧宽 frameW、高 frameH
inline void drawSheetFrame(pa2d::Canvas& canvas, const pa2d::Buffer& sheet,
                           const Animation& anim, int frameW, int frameH,
                           int dx, int dy, int scale) {
    blitFrame(canvas, sheet, anim.frame() * frameW, 0, frameW, frameH, dx, dy, scale);
}

} // namespace demo