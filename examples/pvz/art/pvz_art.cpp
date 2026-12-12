#include "pvz_art.h"

#include <immintrin.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace pa2d;

// ==================== 4. 绘制 ====================
//
// 这一段是「用绘图原语做美术」的正经示范：不用任何图片，全部现画。
//
// 三条规矩（都是从卡通游戏美术里总结出来的）：
//   1. 光源固定在左上 —— 每个物体都是左上亮、右下暗，整屏才像一个世界
//   2. 每种材质给 3 个层次：暗部、本色、亮部。库没有渐变 API，
//      用同色系的深浅 + 半透明叠出来，反而更像手绘
//   3. 剪影优先 —— 植物圆润（亲和），僵尸前倾、手臂前伸（威胁）。
//      把颜色全去掉，光看轮廓也应该认得出是谁
//
// 另外每个物体脚下都有一层接触阴影。少了它，东西像浮在空中。

// ---- 颜色工具：没有渐变，就靠深浅和半透明堆 ----
//
// 注意 Color 的构造函数是 (a, r, g, b)，不是 (r, g, b, a)。
// 直接按 RGB 顺序写会得到一团紫色 —— 踩过一次。
// 所以统一用 rgb()，参数顺序按直觉走。


// 眨眼：每 period 秒眨一次，闭眼只持续 0.11 秒。
// phase 让不同个体的节奏错开，不然一片植物会同时眨眼。

// 萌眼：大黑瞳 + 大白高光 + 小白高光；闭眼时画成一条扁椭圆
void cuteEyes(Canvas& canvas, float cx, float cy, float gap, float r, bool blink) {
    for (int s = -1; s <= 1; s += 2) {
        const float ex = cx + s * gap;
        if (blink) {
            canvas.ellipse(ex, cy, r * 2.1f, r * 0.8f, Style().fill(rgb(48, 38, 34)));
            continue;
        }
        canvas.circle(ex, cy, r, Style().fill(rgb(48, 38, 34)));
        canvas.circle(ex - r * 0.30f, cy - r * 0.35f, r * 0.42f, Style().fill(rgb(255, 255, 255)));
        canvas.circle(ex + r * 0.28f, cy + r * 0.28f, r * 0.20f, Style().fill(rgb(255, 255, 255, 210)));
    }
}

// 腮红：半透明粉
void blush(Canvas& canvas, float cx, float cy, float gap, float w, float h) {
    for (int s = -1; s <= 1; s += 2)
        canvas.ellipse(cx + s * gap, cy, w, h, Style().fill(rgb(255, 150, 160, 95)));
}

// 柔和接地阴影：三层逐渐缩小，边缘不至于一刀切
void softShadow(Canvas& canvas, float cx, float cy, float w, float h) {
    canvas.ellipse(cx, cy, w, h, Style().fill(rgb(0, 0, 0, 46)));
    canvas.ellipse(cx, cy, w * 0.78f, h * 0.78f, Style().fill(rgb(0, 0, 0, 42)));
    canvas.ellipse(cx, cy, w * 0.55f, h * 0.55f, Style().fill(rgb(0, 0, 0, 38)));
}

// 小弧嘴：一段圆弧，朝下弯 = 微笑
void smile(Canvas& canvas, float cx, float cy, float r, float thickness) {
    canvas.sector(cx, cy - r * 0.5f, r, 0.62f, 2.52f, Style().fill(rgb(70, 48, 38)));
}

// 向日葵（萌版）：大脸、双层花瓣、腮红
// 柔光球：多层同心圆朝左上偏移，做出球体光感
void softSphere(Canvas& canvas, float cx, float cy, float r,
                const Color& base, const Color& outline) {
    canvas.circle(cx, cy, r, Style().fill(base).stroke(outline).width(2.0f));
    for (int i = 1; i <= 3; ++i) {
        const float k = (float)i * 0.22f;
        canvas.circle(cx - r * k * 0.55f, cy - r * k * 0.55f, r * (1.0f - k * 0.60f),
                      Style().fill(lift(base, k * 0.55f)));
    }
}

void drawSunflower(Canvas& canvas, float cx, float cy, float t) {
    const Color petalOuter = rgb(255, 206, 84);
    const Color petalInner = rgb(255, 232, 140);
    const Color face       = rgb(226, 170, 104);

    softShadow(canvas, cx, cy + 28.0f, 40.0f, 11.0f);

    // 茎：短粗
    canvas.line(cx, cy + 14.0f, cx - 1.0f, cy + 27.0f,
                Style().stroke(rgb(96, 158, 88)).width(7.0f));
    // 叶：圆润
    canvas.ellipse(cx - 15.0f, cy + 22.0f, 18.0f, 10.0f, -0.35f,
                   Style().fill(rgb(126, 194, 110)).stroke(rgb(78, 134, 74)).width(1.4f));
    canvas.ellipse(cx + 15.0f, cy + 25.0f, 16.0f, 9.0f, 0.30f,
                   Style().fill(rgb(126, 194, 110)).stroke(rgb(78, 134, 74)).width(1.4f));

    // 整体呼吸：脸轻微上下浮动
    const float bob = std::sin(t * 1.8f) * 1.2f;
    const float fy = cy + bob;

    // 花瓣：两层，圆润饱满，角度错开
    const float sway = std::sin(t * 1.6f) * 0.05f;
    for (int layer = 0; layer < 2; ++layer) {
        const int count = 10;
        const float radius = (layer == 0) ? 18.0f : 14.5f;
        const float pw = (layer == 0) ? 15.0f : 12.0f;
        const float ph = (layer == 0) ? 17.0f : 14.0f;
        for (int i = 0; i < count; ++i) {
            const float a = (float)i * 6.2831853f / count + layer * 0.31f + sway;
            const float px = cx + std::cos(a) * radius;
            const float py = fy + std::sin(a) * radius * 0.95f;
            canvas.ellipse(px, py, pw, ph, a,
                           Style().fill(layer == 0 ? petalOuter : petalInner));
        }
    }

    // 脸：大而亮
    canvas.circle(cx, fy, 16.5f, Style().fill(face).stroke(rgb(178, 122, 68)).width(2.0f));
    canvas.circle(cx - 1.5f, fy - 2.0f, 13.5f, Style().fill(lift(face, 0.10f)));
    // 上半部再亮一点，做出球感
    canvas.ellipse(cx - 4.0f, fy - 6.0f, 16.0f, 11.0f, Style().fill(lift(face, 0.20f)));

    // 五官：眼距拉开、眼睛大，这是萌感的主要来源
    cuteEyes(canvas, cx, fy - 2.0f, 6.2f, 3.9f, blinking(t, cx * 0.013f));
    blush(canvas, cx, fy + 4.5f, 10.5f, 5.0f, 3.2f);
    smile(canvas, cx, fy + 7.0f, 4.5f, 1.6f);
}

// 豌豆射手（萌版）：头非常大、炮管短粗、身体小
void drawPeashooter(Canvas& canvas, float cx, float cy, float t, float recoil) {
    const Color body = rgb(150, 222, 126);
    const Color edge = rgb(92, 158, 82);

    softShadow(canvas, cx, cy + 29.0f, 36.0f, 10.0f);

    // 短茎
    canvas.line(cx - 1.0f, cy + 13.0f, cx - 2.0f, cy + 30.0f,
                Style().stroke(rgb(92, 158, 82)).width(7.0f));
    // 小圆叶
    canvas.ellipse(cx - 15.0f, cy + 25.0f, 16.0f, 9.0f, -0.35f,
                   Style().fill(rgb(126, 194, 110)).stroke(edge).width(1.3f));
    canvas.ellipse(cx + 14.0f, cy + 27.0f, 14.0f, 8.0f, 0.30f,
                   Style().fill(rgb(126, 194, 110)).stroke(edge).width(1.3f));

    // 呼吸
    const float breathe = 1.0f + std::sin(t * 2.4f) * 0.025f;
    const float headR = 19.0f * breathe;
    const float hy = cy - 2.0f;

    // 炮管（短粗，圆头）—— 先画，让头压住根部
    const float bx = cx + headR * 0.55f - recoil * 4.0f;
    canvas.rect(bx + 8.0f, hy + 1.0f, 18.0f, 15.0f, 0.0f,
                Style().fill(body).stroke(edge).width(1.8f).radius(7.0f));
    canvas.circle(bx + 17.0f, hy + 1.0f, 7.5f, Style().fill(edge));
    canvas.circle(bx + 17.0f, hy + 1.0f, 4.6f, Style().fill(rgb(64, 104, 58)));

    // 大头
    softSphere(canvas, cx, hy, headR, body, edge);

    // 五官
    cuteEyes(canvas, cx + 1.0f, hy - 3.0f, 6.6f, 4.4f, blinking(t, cx * 0.017f));
    blush(canvas, cx, hy + 5.0f, 12.0f, 5.2f, 3.0f);

    // 投射：开火时炮口有一下亮光
    if (recoil > 0.5f) {
        canvas.circle(bx + 17.0f, hy + 1.0f, 9.0f, Style().fill(rgb(255, 255, 200, 90)));
    }
}

// 坚果墙（萌版）：奶油色、大眼、腮红；受伤后裂开
void drawWallnut(Canvas& canvas, float cx, float cy, float hpRatio, float t) {
    const Color body = rgb(234, 190, 132);
    const Color edge = rgb(168, 116, 66);

    softShadow(canvas, cx, cy + 29.0f, 38.0f, 10.0f);

    canvas.rect(cx, cy - 1.0f, 42.0f, 56.0f, 0.0f,
                Style().fill(body).stroke(edge).width(2.0f).radius(21.0f));
    // 左上柔和高光
    canvas.ellipse(cx - 8.0f, cy - 10.0f, 20.0f, 26.0f, Style().fill(lift(body, 0.16f)));
    canvas.ellipse(cx - 9.0f, cy - 13.0f, 12.0f, 15.0f, Style().fill(lift(body, 0.28f)));
    // 底部压暗
    canvas.ellipse(cx + 1.0f, cy + 21.0f, 28.0f, 11.0f, Style().fill(rgb(0, 0, 0, 36)));

    // 裂纹：绕开五官，只走边缘
    if (hpRatio < 0.66f) {
        canvas.line(cx + 14.0f, cy - 20.0f, cx + 11.0f, cy - 10.0f, Style().stroke(edge).width(2.0f));
        canvas.line(cx + 11.0f, cy - 10.0f, cx + 15.0f, cy - 4.0f, Style().stroke(edge).width(2.0f));
    }
    if (hpRatio < 0.33f) {
        canvas.line(cx - 16.0f, cy + 4.0f, cx - 12.0f, cy + 14.0f, Style().stroke(edge).width(2.0f));
        canvas.line(cx - 12.0f, cy + 14.0f, cx - 17.0f, cy + 21.0f, Style().stroke(edge).width(2.0f));
    }

    // 五官
    cuteEyes(canvas, cx, cy - 2.0f, 7.0f, 4.6f, blinking(t, cx * 0.011f));
    blush(canvas, cx, cy + 4.0f, 12.5f, 5.4f, 3.2f);
    smile(canvas, cx, cy + 8.0f, 5.0f, 1.8f);
}

// 僵尸（萌版）：大头、小身体、短粗四肢、呆毛。不吓人，但一眼是僵尸。
void drawZombie(Canvas& canvas, const Zombie& z, float cy) {
    const Color skin   = rgb(178, 208, 168);
    const Color skinD  = rgb(132, 168, 124);
    const Color shirt  = rgb(120, 132, 168);
    const Color shirtD = rgb(84, 94, 128);
    const Color pants  = rgb(96, 94, 116);
    const Color hair   = rgb(96, 82, 68);

    const float cx = z.x;

    // 行走相位
    const float ph = z.phase * 5.0f;
    const float stride = std::sin(ph) * 5.0f;
    const float bob = std::fabs(std::sin(ph)) * 1.4f;

    softShadow(canvas, cx, cy + 32.0f, 30.0f, 9.0f);

    // 大头的僵尸：头占整体高度的四成
    const float headR = 15.0f;
    const float headY = cy - 16.0f - bob;
    const float bodyTop = headY + headR - 3.0f;    // 头压住身体一点，显得头更大
    const float hipY = bodyTop + 17.0f;

    // 腿：短粗，反向摆
    for (int side = -1; side <= 1; side += 2) {
        const float hx = cx + side * 7.0f;
        const float kx = hx + side * stride;   // 加号：两腿向两侧分开，不会在中间交叉
        canvas.line(hx, hipY, kx, hipY + 11.0f, Style().stroke(pants).width(7.5f));
        canvas.ellipse(kx + 1.5f, hipY + 12.5f, 13.0f, 6.5f, Style().fill(rgb(62, 58, 72)));
    }

    // 身体：小小的梯形
    std::vector<Point> torso = {
        Point(cx - 11.0f, bodyTop),
        Point(cx + 11.0f, bodyTop),
        Point(cx + 8.0f, hipY + 1.0f),
        Point(cx - 8.0f, hipY + 1.0f)
    };
    canvas.polygon(torso, Style().fill(shirt).stroke(shirtD).width(1.8f));

    // 短手：前伸，圆头
    for (int i = 0; i < 2; ++i) {
        const float sy2 = bodyTop + 6.0f + i * 8.0f;
        const float ex = cx - 20.0f;   // 僵尸往左走，手臂朝左前伸
        canvas.line(cx - 9.0f, sy2, ex, sy2 - 2.0f, Style().stroke(skin).width(6.5f));
        canvas.circle(ex - 3.5f, sy2 - 2.0f, 4.6f,
                      Style().fill(lift(skin, 0.10f)).stroke(skinD).width(1.2f));
    }

    // 大头
    softSphere(canvas, cx, headY, headR, skin, skinD);

    // 呆毛：三根小短线
    for (int i = -1; i <= 1; ++i) {
        const float hx = cx + i * 5.0f;
        canvas.line(hx, headY - headR + 1.0f, hx + i * 2.0f, headY - headR - 6.0f,
                    Style().stroke(hair).width(2.2f));
    }

    // 五官：大眼 + 腮红 + 小嘴（露出一颗牙）
    cuteEyes(canvas, cx, headY - 1.0f, 6.0f, 4.2f, blinking(z.phase * 6.0f, cx * 0.019f));
    blush(canvas, cx, headY + 5.5f, 9.5f, 4.6f, 2.8f);
    canvas.rect(cx, headY + 9.0f, 9.0f, 4.0f, 0.0f,
                Style().fill(rgb(58, 42, 40)).radius(2.0f));
    canvas.rect(cx - 2.0f, headY + 9.4f, 2.4f, 2.6f, 0.0f,
                Style().fill(rgb(244, 240, 220)));
}


// 阳光：光晕 + 八道缓慢旋转的光芒 + 三层球感内核
//
// 之前的版本只有五层同心圆，看着像一个「带环的圆点」；
// 加光芒之后才有「会发光的能量」的感觉 —— 而且光芒慢慢转，静止画面也有生气。
// 成本：每个阳光十来个图元，一屏最多十来个阳光，可以忽略。
// 阳光：暖色球体 + 一圈柔和星芒
//
// 原版的光晕是「扩散的光」不是「尖刺」：12 道很宽的浅色椭圆叠两圈，
// alpha 压到 40~60，边缘自然化开。球体用 16 层同心圆做径向渐变。
//
// 试过把整颗阳光烘成小图再缩放贴 —— drawResized 对透明背景处理不好，
// 会出现横向拖影。所以还是每帧用图元画，实测这部分成本可以接受。
// 阳光：调用库里的 glow 原语 —— 一次扫描同时算出径向衰减和星芒
//
// 以前用十几个 circle 叠近似，既有色带又慢（每层都是一次完整光栅化 + 混合）。
// glow 是单像素单次写入，星芒用 Chebyshev 递推算 cos(kθ)，全程乘加、走 SIMD。
// ---- 自研的「径向光晕 + 星芒」光栅化器（示例内部实现，不动库） ----
//
// 为什么不直接用 circle 叠：
//   十几个圆叠近似径向渐变，既有色带，每次都是一遍完整光栅化 + 混合。
//   这里一次扫描把「径向衰减 + 星芒 + 混合」全算完，像素只写一遍。
//
// 星芒怎么算（关键点）：
//   需要 cos(k·θ)。逐像素调 cosf 太贵。
//   用 Chebyshev 递推：T₀(c)=1, T₁(c)=c, Tₙ₊₁(c)=2c·Tₙ(c) − Tₙ₋₁(c)，
//   而 Tₖ(cos θ) ≡ cos(kθ)。所以只要算出 c = cos θ = dx/len，
//   再做 k 次「乘 2、乘、减」就得到 cos(kθ) —— 全是乘加，可以整段向量化。
//
// SIMD：SSE2 一次 4 像素（x64 基线指令集，不需要额外编译开关；
//       Web/ARM 由 compat/ 里的 SIMD 垫片提供）。余数走标量。

// 单个像素的合成（标量版，供收尾和参考）
static void glowPixel(Buffer& buf, int x, int y,
                      float centerX, float centerY, float invR,
                      const Color& inner, const Color& outer,
                      int kRays, float strength, float cosPhase, float sinPhase) {
    const float dx = (float)x + 0.5f - centerX;
    const float dy = (float)y + 0.5f - centerY;
    const float len = std::sqrt(dx * dx + dy * dy);
    const float d = len * invR;
    if (d > 1.0f) return;

    float ray = 1.0f;
    if (kRays > 0) {
        const float c = dx / std::max(len, 1e-6f);
        float t0 = 1.0f, t1 = c;
        for (int i = 2; i <= kRays; ++i) {
            const float t2 = 2.0f * c * t1 - t0;
            t0 = t1; t1 = t2;
        }
        const float s = std::sqrt(std::max(0.0f, 1.0f - c * c));
        ray = t1 * cosPhase - s * sinPhase;
    }

    const float m1 = std::min(1.0f, std::max(0.0f, (d - 0.16f) * 2.1f));
    const float m2 = std::max(0.0f, 1.0f - d);
    const float gain = 1.0f + strength * ray * m1 * m2;

    float f = std::max(0.0f, std::min(1.0f, 1.0f - d));
    f = f * f * (3.0f - 2.0f * f);           // smoothstep，边缘更柔
    const float core = std::max(0.0f, std::min(1.0f, 1.0f - d * (1.0f / 0.34f)));

    float a = (core + (1.0f - core) * f) * gain;
    a = std::max(0.0f, std::min(1.0f, a));

    const float t = std::max(0.0f, std::min(1.0f, d));
    const float ca = (inner.a + (outer.a - inner.a) * t) / 255.0f;
    const float alpha = a * ca;
    if (alpha <= 0.002f) return;

    const int r = (int)(inner.r + (outer.r - inner.r) * t);
    const int g = (int)(inner.g + (outer.g - inner.g) * t);
    const int b = (int)(inner.b + (outer.b - inner.b) * t);

    Color& dst = buf.color[(size_t)y * buf.width + x];
    const int ia = (int)(alpha * 255.0f), inv = 255 - ia;
    dst.r = (uint8_t)((r * ia + dst.r * inv) / 255);
    dst.g = (uint8_t)((g * ia + dst.g * inv) / 255);
    dst.b = (uint8_t)((b * ia + dst.b * inv) / 255);
    dst.a = 255;
}

// 主体：SSE2 四像素一组
void drawGlow(Canvas& canvas, float centerX, float centerY, float radius,
              const Color& inner, const Color& outer,
              int rays, float rayStrength, float rayPhase) {
    if (radius <= 0.0f) return;
    Buffer& buf = canvas.getBuffer();
    if (!buf.color || buf.width <= 0 || buf.height <= 0) return;

    const float invR = 1.0f / radius;
    const int kRays = (rays < 2) ? 0 : rays;
    const float strength = std::min(1.0f, std::max(0.0f, rayStrength));
    const float cosPhase = std::cos(rayPhase);
    const float sinPhase = std::sin(rayPhase);

    const int x0 = std::max(0, (int)std::floor(centerX - radius));
    const int x1 = std::min(buf.width - 1, (int)std::ceil(centerX + radius));
    const int y0 = std::max(0, (int)std::floor(centerY - radius));
    const int y1 = std::min(buf.height - 1, (int)std::ceil(centerY + radius));
    if (x0 > x1 || y0 > y1) return;

    const __m128 cx4 = _mm_set1_ps(centerX);
    const __m128 invR4 = _mm_set1_ps(invR);
    const __m128 one4 = _mm_set1_ps(1.0f);
    const __m128 zero4 = _mm_set1_ps(0.0f);
    const __m128 two4 = _mm_set1_ps(2.0f);
    const __m128 three4 = _mm_set1_ps(3.0f);
    const __m128 eps4 = _mm_set1_ps(1e-6f);
    const __m128 invCore4 = _mm_set1_ps(1.0f / 0.34f);
    const __m128 strength4 = _mm_set1_ps(strength);
    const __m128 cosP4 = _mm_set1_ps(cosPhase);
    const __m128 sinP4 = _mm_set1_ps(sinPhase);
    const __m128 inR4 = _mm_set1_ps(inner.r / 255.0f);
    const __m128 inG4 = _mm_set1_ps(inner.g / 255.0f);
    const __m128 inB4 = _mm_set1_ps(inner.b / 255.0f);
    const __m128 outR4 = _mm_set1_ps(outer.r / 255.0f);
    const __m128 outG4 = _mm_set1_ps(outer.g / 255.0f);
    const __m128 outB4 = _mm_set1_ps(outer.b / 255.0f);
    const __m128 inA4 = _mm_set1_ps(inner.a / 255.0f);
    const __m128 outA4 = _mm_set1_ps(outer.a / 255.0f);

    for (int y = y0; y <= y1; ++y) {
        const __m128 dy4 = _mm_set1_ps((y + 0.5f) - centerY);
        int x = x0;

        for (; x + 3 <= x1; x += 4) {
            const __m128 dx4 = _mm_sub_ps(
                _mm_set_ps(x + 3.5f, x + 2.5f, x + 1.5f, x + 0.5f), cx4);

            const __m128 len = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(dx4, dx4),
                                                      _mm_mul_ps(dy4, dy4)));
            const __m128 d = _mm_mul_ps(len, invR4);
            if (_mm_movemask_ps(_mm_cmple_ps(d, one4)) == 0) continue;

            // cos θ = dx / len
            const __m128 c = _mm_div_ps(dx4, _mm_max_ps(len, eps4));

            __m128 ray = one4;
            if (kRays > 0) {
                // Chebyshev 递推得到 cos(k·θ)
                __m128 t0 = one4, t1 = c;
                for (int i = 2; i <= kRays; ++i) {
                    const __m128 t2 = _mm_sub_ps(_mm_mul_ps(two4, _mm_mul_ps(c, t1)), t0);
                    t0 = t1; t1 = t2;
                }
                // 相位：cos(kθ+φ) = cos(kθ)·cosφ − sin(kθ)·sinφ，sin 用 sqrt(1−c²) 近似
                const __m128 s = _mm_sqrt_ps(_mm_max_ps(zero4,
                                  _mm_sub_ps(one4, _mm_mul_ps(c, c))));
                ray = _mm_sub_ps(_mm_mul_ps(t1, cosP4), _mm_mul_ps(s, sinP4));
            }

            // 星芒掩码：核心外渐显、外缘消失
            const __m128 m1 = _mm_min_ps(one4, _mm_max_ps(zero4,
                                  _mm_mul_ps(_mm_sub_ps(d, _mm_set1_ps(0.16f)),
                                             _mm_set1_ps(2.4f))));
            const __m128 m2 = _mm_max_ps(zero4, _mm_sub_ps(one4, d));
            // 星芒用加性：乘在衰减上只剩一团糊，直接叠到 alpha 上才是尖角
            const __m128 rayPos = _mm_max_ps(zero4, ray);
            const __m128 raySharp = _mm_mul_ps(_mm_mul_ps(rayPos, rayPos), rayPos);
            const __m128 rayAmp = _mm_mul_ps(strength4, _mm_mul_ps(raySharp, _mm_mul_ps(m1, m2)));
            // 径向衰减 + 核心
            __m128 f = _mm_max_ps(zero4, _mm_min_ps(one4, _mm_sub_ps(one4, d)));
            f = _mm_mul_ps(f, _mm_mul_ps(f, _mm_sub_ps(three4, _mm_mul_ps(two4, f))));
            const __m128 core = _mm_max_ps(zero4,
                                 _mm_min_ps(one4, _mm_sub_ps(one4, _mm_mul_ps(d, invCore4))));

            __m128 a = _mm_add_ps(
                _mm_mul_ps(_mm_add_ps(core, _mm_mul_ps(_mm_sub_ps(one4, core), f)),
                           _mm_set1_ps(0.62f)),
                _mm_mul_ps(rayAmp, _mm_set1_ps(0.95f)));
            a = _mm_max_ps(zero4, _mm_min_ps(one4, a));

            // 颜色内→外
            const __m128 t = _mm_max_ps(zero4, _mm_min_ps(one4, d));
            const __m128 red = _mm_add_ps(inR4, _mm_mul_ps(_mm_sub_ps(outR4, inR4), t));
            const __m128 grn = _mm_add_ps(inG4, _mm_mul_ps(_mm_sub_ps(outG4, inG4), t));
            const __m128 blu = _mm_add_ps(inB4, _mm_mul_ps(_mm_sub_ps(outB4, inB4), t));
            const __m128 ca = _mm_add_ps(inA4, _mm_mul_ps(_mm_sub_ps(outA4, inA4), t));
            const __m128 alpha = _mm_mul_ps(a, ca);

            float av[4], rv[4], gv[4], bv[4];
            _mm_storeu_ps(av, alpha);
            _mm_storeu_ps(rv, red);
            _mm_storeu_ps(gv, grn);
            _mm_storeu_ps(bv, blu);

            // 落到像素：4 次的混合开销很小，留在标量里更好读
            for (int k = 0; k < 4; ++k) {
                const int ia = (int)(av[k] * 255.0f);
                if (ia <= 0) continue;
                const int inv = 255 - ia;
                Color& dst = buf.color[(size_t)y * buf.width + x + k];
                const int r = (int)(rv[k] * 255.0f);
                const int g = (int)(gv[k] * 255.0f);
                const int b = (int)(bv[k] * 255.0f);
                dst.r = (uint8_t)((r * ia + dst.r * inv) / 255);
                dst.g = (uint8_t)((g * ia + dst.g * inv) / 255);
                dst.b = (uint8_t)((b * ia + dst.b * inv) / 255);
                dst.a = 255;
            }
        }

        // 标量收尾
        for (; x <= x1; ++x) {
            glowPixel(buf, x, y, centerX, centerY, invR, inner, outer,
                      kRays, strength, cosPhase, sinPhase);
        }
    }
}

void drawSunToken(Canvas& canvas, float x, float y, float t) {
    const float pulse = 1.0f + std::sin(t * 3.0f) * 0.05f;
    const float r = 24.0f * pulse;          // 光晕外缘

    // 一次扫描画完「径向衰减 + 星芒」：暖橙外缘、金黄核心
    drawGlow(canvas, x, y, r,
             rgb(255, 232, 120), rgb(226, 120, 20, 0),
             12, 1.05f, t * 0.40f);

    // 球体：三层实心圆，做出「蛋黄」的核
    const float core = r * 0.34f;
    canvas.circle(x, y, core, Style().fill(rgb(255, 208, 64)));
    canvas.circle(x - core * 0.12f, y - core * 0.14f, core * 0.80f,
                  Style().fill(rgb(255, 236, 130)));
    canvas.circle(x - core * 0.26f, y - core * 0.28f, core * 0.42f,
                  Style().fill(rgb(255, 252, 214)));
}
// ---- 距离场小工具（骷髅的光栅化器要用）----
inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// 旋转椭圆的近似距离（负值在内部）
inline float sdEllipseRaw(float px, float py, float cx, float cy,
                          float rx, float ry, float ang) {
    const float c = std::cos(ang), s = std::sin(ang);
    const float dx = px - cx, dy = py - cy;
    const float u = dx * c + dy * s;
    const float v = -dx * s + dy * c;
    const float kx = u / rx, ky = v / ry;
    return (std::sqrt(kx * kx + ky * ky) - 1.0f) * std::min(rx, ry);
}

// 圆角矩形的距离（负值在内部）
inline float sdBoxRaw(float px, float py, float cx, float cy,
                      float hw, float hh, float) {
    const float dx = std::fabs(px - cx) - hw;
    const float dy = std::fabs(py - cy) - hh;
    const float ax = std::max(dx, 0.0f), ay = std::max(dy, 0.0f);
    return std::sqrt(ax * ax + ay * ay) + std::min(std::max(dx, dy), 0.0f);
}

// ---- 骷髅头：自研光栅化函数（逐像素距离场 + SSE2） ----
//
// 和 drawGlow 一个思路：一次扫描把「形体、孔洞、明暗、边缘」全算完。
//
// 形体：颅骨椭圆 ∪ 下颌椭圆（并集 = 取两个距离的较小值）
// 挖洞：两个眼窝、鼻腔三角、三道牙缝 —— 从形体里减掉（max(d, -hole)）
// 明暗：以左上一点为光源，按距离给石色，并让孔洞边缘压暗成「内阴影」
// 边缘：距离接近 0 的窄带压成深石色，当作刻出来的轮廓
//
// SSE2 一次 4 像素；余数走标量（同一套公式，便于对照）。

// 单个像素的距离（标量版）
// 单个像素的距离。返回形体的距离；同时带出「眼窝/鼻腔」的距离，
// 供明暗阶段判断「这个像素是不是在洞里」（负值 = 在洞里）。
static float skullDistance(float px, float py, float cx, float cy, float r,
                           float& outSock, float& outNose, float& outGap) {
    // 颅骨 + 下颌（并集：取较小值）
    const float dCran = sdEllipseRaw(px, py, cx, cy - r * 0.18f, r * 1.00f, r * 0.78f, 0.0f);
    const float dJaw  = sdEllipseRaw(px, py, cx, cy + r * 0.52f, r * 0.54f, r * 0.44f, 0.0f);
    float d = std::min(dCran, dJaw);

    // 眼窝：两个向外下倾的椭圆
    const float sL = sdEllipseRaw(px, py, cx - r * 0.38f, cy - r * 0.16f,
                                  r * 0.30f, r * 0.34f, -0.26f);
    const float sR = sdEllipseRaw(px, py, cx + r * 0.38f, cy - r * 0.16f,
                                  r * 0.30f, r * 0.34f, 0.26f);
    const float sock = std::min(sL, sR);
    // 不挖穿：孔洞只在明暗阶段涂暗，剪影保持完整 —— 否则会透出背景

    // 鼻腔：一个窄椭圆近似倒三角
    const float nose = sdEllipseRaw(px, py, cx, cy + r * 0.22f, r * 0.10f, r * 0.12f, 0.0f);

    // 三道牙缝
    const float ty = cy + r * 0.62f;
    float gapMin = 1e9f;
    for (int i = -1; i <= 1; ++i) {
        const float gap = sdBoxRaw(px, py, cx + i * r * 0.17f, ty, r * 0.014f, r * 0.085f, 0.0f);
        if (gap < gapMin) gapMin = gap;
    }
    outSock = sock;
    outNose = nose;
    outGap  = gapMin;
    return d;
}

void drawSkull(Canvas& canvas, float cx, float cy, float scale) {
    const float r = 26.0f * scale;
    Buffer& buf = canvas.getBuffer();
    if (!buf.color) return;

    const int x0 = std::max(0, (int)std::floor(cx - r * 1.25f));
    const int x1 = std::min(buf.width - 1, (int)std::ceil(cx + r * 1.25f));
    const int y0 = std::max(0, (int)std::floor(cy - r * 1.20f));
    const int y1 = std::min(buf.height - 1, (int)std::ceil(cy + r * 1.20f));
    if (x0 > x1 || y0 > y1) return;

    const Color stoneLo = rgb(112, 116, 132);
    const Color stoneHi = rgb(214, 218, 228);
    const Color edgeCol = rgb(74, 78, 94);
    const Color hollow  = rgb(38, 40, 54);

    const float lx = cx - r * 0.55f, ly = cy - r * 0.65f;   // 光源（左上）

    for (int y = y0; y <= y1; ++y) {
        const float py = (float)y + 0.5f;
        for (int x = x0; x <= x1; ++x) {
            const float px = (float)x + 0.5f;

            float sockD = 0.0f, noseD = 0.0f, gapD = 1e9f;
            const float d = skullDistance(px, py, cx, cy, r, sockD, noseD, gapD);
            const float cov = clamp01(0.5f - d);
            if (cov <= 0.002f) continue;

            // 明暗：离光源越近越亮
            const float dx = px - lx, dy = py - ly;
            const float k = clamp01(1.0f - std::sqrt(dx * dx + dy * dy) / (r * 2.3f));
            Color c;
            c.r = (uint8_t)(stoneLo.r + (stoneHi.r - stoneLo.r) * k);
            c.g = (uint8_t)(stoneLo.g + (stoneHi.g - stoneLo.g) * k);
            c.b = (uint8_t)(stoneLo.b + (stoneHi.b - stoneLo.b) * k);
            c.a = 255;

            // 洞里填深色；洞边压一圈内阴影，做出「凹进去」的感觉
            const float hole = std::min(std::min(sockD, noseD), gapD);
            if (hole < 0.0f) {
                c = hollow;
                const float depth = clamp01(-hole / (r * 0.30f));
                c = mixColor(c, rgb(20, 20, 30), depth * 0.5f);
            } else if (hole < 2.4f) {
                const float t = 1.0f - hole / 2.4f;
                c = mixColor(c, hollow, t * 0.60f);
            }
            // 轮廓：贴近形体边界的一窄带压暗
            const float ae = std::fabs(d);
            if (ae < 1.6f) {
                const float t = 1.0f - ae / 1.6f;
                c = mixColor(c, edgeCol, t * 0.85f);
            }

            Color& dst = buf.color[(size_t)y * buf.width + x];
            const int ia = (int)(cov * 255.0f), inv = 255 - ia;
            dst.r = (uint8_t)((c.r * ia + dst.r * inv) / 255);
            dst.g = (uint8_t)((c.g * ia + dst.g * inv) / 255);
            dst.b = (uint8_t)((c.b * ia + dst.b * inv) / 255);
            dst.a = 255;
        }
    }
}


void drawLawn(Canvas& canvas, float t) {
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            const float x0 = (float)(LAWN_X + c * CELL);
            const float y0 = (float)(LAWN_Y + r * CELL);
            const bool alt = ((r + c) & 1) != 0;
            canvas.rect(x0, y0, (float)CELL, (float)CELL,
                        Style().fill(alt ? rgb(62, 104, 54) : rgb(54, 94, 48)));

            unsigned h = (unsigned)(r * 73856093) ^ (unsigned)(c * 19349663);
            for (int i = 0; i < 9; ++i) {
                h = h * 1664525u + 1013904223u;
                const float bx = x0 + 5.0f + (float)((h >> 8) % (unsigned)(CELL - 10));
                h = h * 1664525u + 1013904223u;
                const float by = y0 + 7.0f + (float)((h >> 8) % (unsigned)(CELL - 12));
                const float len = 3.0f + (float)((h >> 16) % 3u);
                const float sway = std::sin(t * 1.25f + bx * 0.05f + by * 0.031f) * 1.3f;
                canvas.line(bx, by, bx + sway, by - len,
                            Style().stroke(alt ? rgb(80, 128, 64) : rgb(72, 118, 58)).width(1.7f));
            }
        }
    }
}

// ==================== 4.5 经典版界面 ====================
//
// 参照原版的构图：
//     主菜单   —— 墓地 + 三块墓碑当按钮，月亮、雾
//     游戏中   —— 顶部是纸质种子卡槽，左边是房子，右边草坪边上立几块墓碑
//
// 全部用绘图原语画，和游戏里的美术是同一套语言。

// 墓碑：上半圆 + 下半方，石材有层次，底部一点青苔
void drawTombstone(Canvas& canvas, float cx, float cy, float w, float h, bool lit) {
    const Color stone  = lit ? rgb(150, 156, 168) : rgb(112, 118, 132);
    const Color stoneD = rgb(74, 78, 92);
    const Color stoneL = lit ? rgb(186, 192, 204) : rgb(142, 148, 162);

    const float halfW = w / 2.0f;
    const float top = cy - h / 2.0f;
    const float bottom = cy + h / 2.0f;

    // 影子
    canvas.ellipse(cx, bottom + 4.0f, halfW * 1.25f, 8.0f, Style().fill(rgb(0, 0, 0, 60)));

    // 碑身：底下方形 + 顶上圆形
    canvas.rect(cx, (top + halfW + bottom) / 2.0f, w, bottom - (top + halfW),
                0.0f, Style().fill(stone));
    canvas.circle(cx, top + halfW, halfW, Style().fill(stone));

    // 左上高光
    canvas.ellipse(cx - halfW * 0.42f, cy - h * 0.18f, w * 0.16f, h * 0.20f,
                   Style().fill(lift(stone, 0.12f)));
    // 描边：用两段圆角矩形叠出轮廓感（库没有描边椭圆的组合）
    canvas.rect(cx, (top + halfW + bottom) / 2.0f, w, bottom - (top + halfW),
                0.0f, Style().stroke(stoneD).width(2.0f));
    canvas.circle(cx, top + halfW, halfW, Style().stroke(stoneD).width(2.0f));

    // 底部青苔
    canvas.ellipse(cx, bottom - 6.0f, halfW * 0.95f, 6.0f, Style().fill(rgb(78, 108, 64, 180)));

    // 裂纹
    canvas.line(cx + halfW * 0.45f, top + halfW * 1.4f, cx + halfW * 0.28f, cy + h * 0.16f,
                Style().stroke(stoneD).width(1.6f));
    canvas.line(cx - halfW * 0.55f, cy + h * 0.06f, cx - halfW * 0.30f, bottom - 10.0f,
                Style().stroke(stoneD).width(1.4f));

    (void)stoneL;
}

// 主菜单：夜空 + 月亮 + 墓地剪影 + 三块墓碑
// 木质招牌：木板 + 钉子 + 刻字。主菜单的按钮用它，比石碑更像原版
void drawWoodSign(Canvas& canvas, float cx, float cy, float w, float h, bool lit) {
    const Color wood  = lit ? rgb(164, 122, 74) : rgb(122, 88, 56);
    const Color edge  = rgb(74, 50, 32);
    const Color band  = lit ? rgb(142, 104, 62) : rgb(104, 74, 48);

    canvas.ellipse(cx, cy + h / 2.0f + 6.0f, w * 0.55f, 7.0f, Style().fill(rgb(0, 0, 0, 70)));

    canvas.rect(cx, cy, w, h, 0.0f, Style().fill(wood).stroke(edge).width(3.0f).radius(6.0f));
    // 两条横板缝
    canvas.line(cx - w / 2 + 4.0f, cy - h * 0.18f, cx + w / 2 - 4.0f, cy - h * 0.18f,
                Style().stroke(band).width(2.0f));
    canvas.line(cx - w / 2 + 4.0f, cy + h * 0.20f, cx + w / 2 - 4.0f, cy + h * 0.20f,
                Style().stroke(band).width(2.0f));
    // 四颗钉子
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            canvas.circle(cx + sx * (w / 2 - 8.0f), cy + sy * (h / 2 - 7.0f), 2.6f,
                          Style().fill(rgb(196, 178, 140)));
        }
    }
}

// 枯树：主干 + 几根分叉，全用 stroke 画
void drawDeadTree(Canvas& canvas, float x, float baseY, float h, float lean) {
    const Color bark = rgb(48, 40, 40);
    const float topX = x + lean;
    const float topY = baseY - h;
    canvas.line(x, baseY, topX, topY, Style().stroke(bark).width(7.0f));
    // 三根分叉
    canvas.line(topX, topY + h * 0.30f, topX - h * 0.28f, topY - h * 0.02f,
                Style().stroke(bark).width(4.0f));
    canvas.line(topX, topY + h * 0.18f, topX + h * 0.30f, topY - h * 0.10f,
                Style().stroke(bark).width(4.0f));
    canvas.line(topX - h * 0.28f, topY - h * 0.02f, topX - h * 0.40f, topY - h * 0.22f,
                Style().stroke(bark).width(2.5f));
    canvas.line(topX + h * 0.30f, topY - h * 0.10f, topX + h * 0.44f, topY - h * 0.30f,
                Style().stroke(bark).width(2.5f));
}

// 僵尸手：从画面下沿伸出来，四根手指张开。原版封面上的标志性元素
void drawZombieHand(Canvas& canvas, float x, float y) {
    const Color skin  = rgb(178, 208, 168);
    const Color skinD = rgb(126, 160, 118);
    // 袖子
    canvas.rect(x, y + 46.0f, 54.0f, 46.0f, 0.0f, Style().fill(rgb(96, 104, 132)).radius(8.0f));
    // 手腕
    canvas.rect(x, y + 20.0f, 30.0f, 34.0f, 0.0f, Style().fill(skin).stroke(skinD).width(2.0f).radius(10.0f));
    // 四根手指
    for (int i = 0; i < 4; ++i) {
        const float fx = x - 16.0f + i * 11.0f;
        const float len = 26.0f - std::fabs(i - 1.5f) * 4.0f;
        canvas.line(x + (i - 1.5f) * 7.0f, y + 6.0f, fx, y - len, Style().stroke(skin).width(9.0f));
        canvas.circle(fx, y - len, 5.0f, Style().fill(lift(skin, 0.10f)).stroke(skinD).width(1.2f));
    }
}

// 白云：几个圆叠出来的
void drawCloud(Canvas& canvas, float x, float y, float s, uint8_t alpha) {
    const Color c = rgb(255, 255, 255, alpha);
    canvas.circle(x, y, 22.0f * s, Style().fill(c));
    canvas.circle(x - 26.0f * s, y + 6.0f * s, 17.0f * s, Style().fill(c));
    canvas.circle(x + 26.0f * s, y + 5.0f * s, 19.0f * s, Style().fill(c));
    canvas.ellipse(x, y + 12.0f * s, 52.0f * s, 15.0f * s, 0.0f, Style().fill(c));
}

// ==================== 主菜单 ====================
//
// 结构不变（天空 / 大树 / 小屋 / 小路 / 石板碑 + 木牌 / 标题），
// 但把不动的部分烘进一张 Canvas，每帧只 blit —— 这样草地、树冠、石头纹理
// 都可以画得很细，而不影响帧率。每帧只重画云、飞鸟和三行模式名。

// 静态背景：除了云、飞鸟和悬停高亮，其余全画在这里
void buildMenuBackground(Canvas& bg) {
    // ---- 天空：四层压暗 ----
    bg.rect(0, 0, (float)W, (float)H, Style().fill(rgb(138, 202, 236)));
    bg.rect(0, 0, (float)W, 300.0f, Style().fill(rgb(122, 190, 230)));
    bg.rect(0, 0, (float)W, 170.0f, Style().fill(rgb(104, 178, 224)));
    bg.rect(0, 0, (float)W, 80.0f, Style().fill(rgb(90, 166, 218)));
    // 右上角的太阳光晕
    for (int i = 5; i >= 1; --i) {
        const float k = (float)i / 5.0f;
        bg.circle(706.0f, 62.0f, 46.0f + k * 62.0f,
                  Style().fill(rgb(255, 250, 210, (int)(12 + 10 * (1.0f - k)))));
    }
    bg.circle(706.0f, 62.0f, 34.0f, Style().fill(rgb(255, 252, 226)));
    bg.circle(706.0f, 62.0f, 26.0f, Style().fill(rgb(255, 255, 244)));

    // ---- 远山：两层 ----
    bg.polygon({ Point(0, 316), Point(150, 250), Point(330, 300),
                 Point(520, 238), Point(700, 296), Point(800, 258),
                 Point(800, 600), Point(0, 600) },
               Style().fill(rgb(126, 180, 126)));
    bg.polygon({ Point(0, 348), Point(210, 300), Point(430, 344),
                 Point(660, 292), Point(800, 330), Point(800, 600), Point(0, 600) },
               Style().fill(rgb(110, 168, 110)));

    // ---- 草地 ----
    bg.rect(0, 360.0f, (float)W, (float)H - 360.0f, Style().fill(rgb(104, 176, 74)));
    bg.polygon({ Point(0, 380), Point(260, 356), Point(560, 384),
                 Point(800, 352), Point(800, 600), Point(0, 600) },
               Style().fill(rgb(92, 164, 66)));
    // 草丛（在整块草地上撒）
    for (int i = 0; i < 150; ++i) {
        unsigned h = (unsigned)(i * 2654435761u);
        const float tx = (float)((h >> 5) % (unsigned)W);
        const float ty = 386.0f + (float)((h >> 15) % 214u);
        tuft(bg, tx, ty, h, 4, ((h >> 22) & 1u) ? rgb(112, 186, 80) : rgb(84, 154, 60));
    }
    // 小花
    for (int i = 0; i < 24; ++i) {
        unsigned h = (unsigned)(i * 2246822519u);
        const float fx = (float)((h >> 7) % (unsigned)W);
        const float fy = 392.0f + (float)((h >> 17) % 200u);
        const bool white = ((h >> 25) & 1u) != 0;
        bg.circle(fx, fy, 1.8f, Style().fill(white ? rgb(248, 248, 228) : rgb(252, 226, 120)));
    }

    // ---- 泥地小路：从画面下沿弯向右后方，带石子 ----
    for (int i = 0; i < 34; ++i) {
        const float k = (float)i / 33.0f;
        const float px = 214.0f + std::sin(k * 2.4f) * 92.0f - k * 34.0f;
        const float py = 596.0f - k * 156.0f;
        const float rw = 62.0f - k * 26.0f;
        bg.ellipse(px, py, rw, rw * 0.34f, 0.0f, Style().fill(rgb(182, 150, 108)));
    }
    for (int i = 0; i < 26; ++i) {
        unsigned h = (unsigned)(i * 1664525u + 1013904223u);
        const float k = (float)((h >> 8) % 30u) / 29.0f;
        const float px = 214.0f + std::sin(k * 2.4f) * 92.0f - k * 34.0f + (float)((h >> 16) % 40u) - 20.0f;
        const float py = 596.0f - k * 156.0f + (float)((h >> 20) % 12u) - 6.0f;
        bg.ellipse(px, py, 4.0f + (float)((h >> 24) % 3u), 2.6f, 0.0f,
                   Style().fill(rgb(150, 118, 80)));
    }

    // ---- 中景小屋 ----
    {
        const float wallCX = 300.0f, wallCY = 292.0f, wallW = 120.0f, wallH = 80.0f;
        // 墙 + 底部阴影
        bg.rect(wallCX, wallCY, wallW, wallH, 0.0f, Style().fill(rgb(242, 228, 198)));
        bg.rect(wallCX, wallCY + wallH / 2 - 6.0f, wallW, 12.0f, 0.0f,
                Style().fill(rgb(214, 198, 168)));
        // 屋顶：出檐
        bg.polygon({ Point(wallCX - wallW / 2 - 12.0f, wallCY - wallH / 2 + 2.0f),
                     Point(wallCX, wallCY - wallH / 2 - 44.0f),
                     Point(wallCX + wallW / 2 + 12.0f, wallCY - wallH / 2 + 2.0f) },
                   Style().fill(rgb(200, 92, 76)));
        // 屋面暗侧
        bg.polygon({ Point(wallCX, wallCY - wallH / 2 - 44.0f),
                     Point(wallCX + wallW / 2 + 12.0f, wallCY - wallH / 2 + 2.0f),
                     Point(wallCX + 6.0f, wallCY - wallH / 2 + 2.0f) },
                   Style().fill(rgb(168, 72, 60)));
        // 檐口
        bg.rect(wallCX, wallCY - wallH / 2 + 3.0f, wallW + 24.0f, 7.0f, 0.0f,
                Style().fill(rgb(120, 58, 48)));
        // 烟囱
        bg.rect(wallCX + 36.0f, wallCY - wallH / 2 - 30.0f, 18.0f, 32.0f, 0.0f,
                Style().fill(rgb(172, 132, 106)));
        bg.rect(wallCX + 36.0f, wallCY - wallH / 2 - 30.0f, 18.0f, 32.0f, 0.0f,
                Style().stroke(rgb(130, 96, 74)).width(1.6f));
        // 门 + 门框
        bg.rect(wallCX - 26.0f, wallCY + 14.0f, 28.0f, 42.0f, 0.0f,
                Style().fill(rgb(134, 92, 60)).stroke(rgb(92, 60, 38)).width(2.0f).radius(3.0f));
        bg.circle(wallCX - 16.0f, wallCY + 20.0f, 1.8f, Style().fill(rgb(226, 190, 120)));
        // 两扇窗
        for (int i = 0; i < 2; ++i) {
            const float wx = wallCX + 6.0f + i * 30.0f, wy = wallCY - 8.0f;
            bg.rect(wx, wy, 22.0f, 22.0f, 0.0f,
                    Style().fill(rgb(188, 226, 244)).stroke(rgb(134, 92, 60)).width(2.0f).radius(2.0f));
            bg.line(wx, wy - 11.0f, wx, wy + 11.0f, Style().stroke(rgb(134, 92, 60)).width(1.6f));
            bg.line(wx - 11.0f, wy, wx + 11.0f, wy, Style().stroke(rgb(134, 92, 60)).width(1.6f));
        }
        // 门前石阶
        bg.ellipse(wallCX - 26.0f, wallCY + 44.0f, 48.0f, 10.0f, 0.0f, Style().fill(rgb(182, 150, 108)));
    }

    // ---- 左边大树：树干 + 七团树冠 ----
    {
        const float tx = 96.0f;
        // 树干
        bg.rect(tx, 286.0f, 46.0f, 274.0f, 0.0f, Style().fill(rgb(124, 90, 58)));
        // 树皮纹
        for (int i = 0; i < 5; ++i) {
            const float lx = tx - 14.0f + i * 7.0f;
            bg.line(lx, 176.0f, lx + 1.5f, 418.0f, Style().stroke(rgb(102, 72, 44)).width(1.6f));
        }
        // 根部的扩张
        bg.ellipse(tx, 420.0f, 40.0f, 12.0f, 0.0f, Style().fill(rgb(112, 80, 50)));
        // 树冠：两层，先暗后亮
        const float cx0 = tx, cy0 = 150.0f;
        bg.circle(cx0 - 34.0f, cy0 + 30.0f, 54.0f, Style().fill(rgb(78, 148, 56)));
        bg.circle(cx0 + 40.0f, cy0 + 32.0f, 56.0f, Style().fill(rgb(78, 148, 56)));
        bg.circle(cx0, cy0 - 4.0f, 64.0f, Style().fill(rgb(78, 148, 56)));
        bg.circle(cx0 - 20.0f, cy0 + 6.0f, 58.0f, Style().fill(rgb(92, 166, 64)));
        bg.circle(cx0 + 26.0f, cy0 + 10.0f, 54.0f, Style().fill(rgb(92, 166, 64)));
        bg.circle(cx0 + 2.0f, cy0 - 26.0f, 48.0f, Style().fill(rgb(104, 180, 72)));
        bg.circle(cx0 - 14.0f, cy0 - 34.0f, 34.0f, Style().fill(rgb(118, 194, 82)));
        // 树冠底部压暗
        bg.ellipse(cx0, cy0 + 46.0f, 96.0f, 22.0f, 0.0f, Style().fill(rgb(62, 124, 46, 150)));
    }

    // ---- 石板碑 ----
    {
        // 底座
        bg.rect(MON_CX, MON_CY + MON_H / 2 - 12.0f, MON_W + 30.0f, 48.0f, 0.0f,
                Style().fill(rgb(98, 102, 114)).radius(10.0f));
        bg.rect(MON_CX, MON_CY + MON_H / 2 - 26.0f, MON_W + 14.0f, 26.0f, 0.0f,
                Style().fill(rgb(120, 124, 138)));
        // 碑身
        bg.rect(MON_CX, MON_CY, MON_W, MON_H, 0.0f,
                Style().fill(rgb(128, 134, 150)).stroke(rgb(70, 74, 88)).width(4.0f).radius(14.0f));
        // 顶部圆弧
        bg.ellipse(MON_CX, MON_CY - MON_H / 2 + 10.0f, MON_W * 0.94f, 92.0f,
                   Style().fill(rgb(140, 146, 162)));
        // 左右斜角高光/暗边
        bg.rect(MON_CX - MON_W / 2 + 14.0f, MON_CY, 12.0f, MON_H - 46.0f, 0.0f,
                Style().fill(rgb(152, 158, 174)));
        bg.rect(MON_CX + MON_W / 2 - 14.0f, MON_CY, 12.0f, MON_H - 46.0f, 0.0f,
                Style().fill(rgb(104, 108, 122)));
        // 石头颗粒
        for (int i = 0; i < 90; ++i) {
            unsigned h = (unsigned)(i * 2654435761u);
            const float sx = MON_CX - MON_W / 2 + 12.0f + (float)((h >> 6) % (unsigned)(MON_W - 24));
            const float sy = MON_CY - MON_H / 2 + 20.0f + (float)((h >> 16) % (unsigned)(MON_H - 40));
            const int v = (int)((h >> 24) % 16u);
            bg.circle(sx, sy, 1.2f + (float)((h >> 12) % 2u),
                      Style().fill(rgb((uint8_t)(120 + v), (uint8_t)(126 + v), (uint8_t)(142 + v))));
        }
        // 骷髅
        drawSkull(bg, MON_CX, MON_CY - MON_H / 2 + 34.0f, 1.0f);
    }

    // ---- 标题：三层叠印 ----
    bg.textCentered(W / 2 + 3, 60, "植物大战僵尸", 46, rgb(34, 56, 30), FontStyle::Bold);
    bg.textCentered(W / 2, 57, "植物大战僵尸", 46, rgb(130, 200, 92), FontStyle::Bold);
    bg.textCentered(W / 2 - 1, 55, "植物大战僵尸", 46, rgb(166, 226, 124), FontStyle::Bold);

    // ---- 底部提示：烘进背景 ----
    bg.textCentered(W / 2, H - 20, "点石板上的模式开始 · 游戏中按 R 重来", 14, rgb(228, 244, 220));
}

// 左上角木牌：挂在树上（画在云之后，否则会被云挡住）
void drawMenuSign(Canvas& canvas) {
    // ---- 左上角木牌：木板 + 板缝 + 钉子 + 两根绳 ----
    {
        const float bx = 130.0f, by = 118.0f, bw = 200.0f, bh = 76.0f;
        canvas.line(bx - 52.0f, by - bh / 2 + 6.0f, bx - 30.0f, by - bh / 2 - 30.0f,
                Style().stroke(rgb(96, 74, 48)).width(3.0f));
        canvas.line(bx + 52.0f, by - bh / 2 + 6.0f, bx + 30.0f, by - bh / 2 - 30.0f,
                Style().stroke(rgb(96, 74, 48)).width(3.0f));
        canvas.rect(bx + 6.0f, by + 7.0f, bw, bh, 0.0f, Style().fill(rgb(0, 0, 0, 60)).radius(8.0f));
        canvas.rect(bx, by, bw, bh, 0.0f,
                Style().fill(rgb(150, 112, 70)).stroke(rgb(96, 68, 42)).width(3.0f).radius(8.0f));
        for (int i = 0; i < 3; ++i) {
            const float ly = by - bh / 2 + 20.0f + i * 18.0f;
            canvas.line(bx - bw / 2 + 8.0f, ly, bx + bw / 2 - 8.0f, ly,
                    Style().stroke(rgb(126, 92, 56)).width(2.0f));
        }
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                canvas.circle(bx + sx * (bw / 2 - 12.0f), by + sy * (bh / 2 - 12.0f), 3.0f,
                          Style().fill(rgb(198, 180, 142)));
            }
        }
        canvas.text((int)(bx - bw / 2 + 18), (int)(by - 22.0f), "欢迎回来", 18,
                rgb(72, 48, 28), FontStyle::Bold);
        canvas.text((int)(bx - bw / 2 + 18), (int)(by + 6.0f), "PA2D 示例", 16, rgb(96, 68, 44));
    }

}

// 主菜单：blit 静态背景 + 画会动的东西
void drawMenu(Canvas& canvas, int hovered, float t) {
    static Canvas menuBg(W, H, rgb(0, 0, 0));
    static bool menuBuilt = false;
    if (!menuBuilt) {
        buildMenuBackground(menuBg);
        menuBuilt = true;
    }
    canvas.blit(menuBg, 0, 0);

    // ---- 云：几团缓慢漂移 ----
    struct Cloud { float x, y, s, speed, alpha; };
    const Cloud clouds[4] = {
        { 160.0f, 96.0f, 1.15f, 6.0f, 210.0f },
        { 470.0f, 150.0f, 0.72f, 4.2f, 140.0f },
        { 640.0f, 74.0f, 0.92f, 5.1f, 170.0f },
        { 300.0f, 60.0f, 0.60f, 3.4f, 120.0f },
    };
    for (const Cloud& c : clouds) {
        const float x = std::fmod(c.x + t * c.speed, (float)W + 240.0f) - 120.0f;
        drawCloud(canvas, x, c.y, c.s, (uint8_t)c.alpha);
    }

    // ---- 飞鸟：两只慢慢扇翅 ----
    for (int i = 0; i < 2; ++i) {
        const float bx = std::fmod(220.0f + i * 260.0f + t * (18.0f + i * 5.0f), (float)W + 160.0f) - 80.0f;
        const float by = 110.0f + i * 42.0f + std::sin(t * 1.2f + i) * 5.0f;
        const float flap = std::sin(t * 5.0f + i * 1.7f) * 4.0f;
        const Color bird = rgb(70, 84, 78, 210);
        canvas.line(bx - 9.0f, by + flap, bx, by, Style().stroke(bird).width(2.2f));
        canvas.line(bx, by, bx + 9.0f, by + flap, Style().stroke(bird).width(2.2f));
    }

    // ---- 木牌（在云之后画，才不会被遮住）----
    drawMenuSign(canvas);

    // ---- 三行模式名：悬停时整行提亮 ----
    const char* rows[3] = { "冒险模式", "玩法说明", "重新开始" };
    for (int i = 0; i < 3; ++i) {
        const float ry = ROW_Y0 + i * ROW_H;
        const bool lit = (hovered == i);
        canvas.rect(MON_CX, ry, ROW_W, ROW_H - 10.0f, 0.0f,
                    Style().fill(lit ? rgb(92, 98, 116) : rgb(110, 116, 132)).radius(6.0f));
        // 刻槽内阴影：上沿暗、下沿亮
        canvas.rect(MON_CX, ry - (ROW_H - 10.0f) / 2 + 2.0f, ROW_W, 4.0f, 0.0f,
                    Style().fill(rgb(72, 76, 92, 170)));
        canvas.rect(MON_CX, ry + (ROW_H - 10.0f) / 2 - 3.0f, ROW_W, 3.0f, 0.0f,
                    Style().fill(rgb(160, 166, 182, 120)));
        canvas.rect(MON_CX, ry, ROW_W, ROW_H - 10.0f, 0.0f,
                    Style().stroke(lit ? rgb(196, 206, 222) : rgb(86, 90, 104)).width(2.0f).radius(6.0f));
        canvas.textCentered((int)MON_CX, (int)(ry - 12.0f), rows[i], 26,
                            lit ? rgb(255, 252, 224) : rgb(228, 234, 242), FontStyle::Bold);
    }
}


void drawHelp(Canvas& canvas) {
    canvas.rect(0, 0, (float)W, (float)H, Style().fill(rgb(26, 30, 46)));
    canvas.textCentered(W / 2, 70, "玩法说明", 40, rgb(210, 232, 170), FontStyle::Bold);

    const char* lines[] = {
        "1. 点顶部的种子卡片选中植物",
        "2. 点草坪上的格子把它种下去",
        "3. 天上会掉阳光，点一下收进钱包",
        "4. 向日葵产阳光，豌豆射手打僵尸，坚果墙挡路",
        "5. 撑过三波僵尸就赢了；有僵尸走进屋就输",
        "",
        "快捷键：R 重来   Esc / 右键 回主菜单",
    };
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
        canvas.textCentered(W / 2, 160 + i * 38, lines[i], 19, rgb(196, 206, 190));
    }
    canvas.textCentered(W / 2, H - 60, "按任意键返回", 16, rgb(130, 146, 130));
}

// 游戏中顶部的纸质种子卡槽
// 顶部：天空 + 白栅栏（原版草坪上方那道）
// ==================== 静态背景（烘一次，每帧只 blit） ====================
//
// 原版的草地是「画出来的」：密到发毛的草叶、深浅斑块、零星小花。
// 每帧重画几千笔显然不划算 —— 但背景本来就不动。
//
// 所以：启动时把天空、栅栏、泥土、砖路、草地全画进一张 Canvas，
// 之后每帧只做一次 blit（一次整块拷贝）。这样背景可以画得多细都行，
// 运行时成本和一张图一样。

// 一小片草：几根长短不一的草叶，方向略有偏差
void tuft(Canvas& canvas, float x, float y, uint32_t seed, int blades, const Color& c) {
    unsigned h = seed;
    for (int i = 0; i < blades; ++i) {
        h = h * 1664525u + 1013904223u;
        const float bx = x + (float)((h >> 8) % 22u) - 11.0f;
        h = h * 1664525u + 1013904223u;
        const float by = y + (float)((h >> 8) % 14u) - 7.0f;
        h = h * 1664525u + 1013904223u;
        const float len = 4.0f + (float)((h >> 8) % 5u);
        const float lean = (float)((h >> 16) % 7u) - 3.0f;
        canvas.line(bx, by, bx + lean * 0.6f, by - len, Style().stroke(c).width(1.4f));
    }
}

// 把整个不动的场景画进 bg
void buildBackground(Canvas& bg) {
    // ---- 天空 ----
    bg.clear(rgb(146, 202, 238));
    bg.rect(0, 0, (float)W, 40.0f, Style().fill(rgb(132, 192, 234)));

    // ---- 白栅栏 ----
    for (int i = 0; i < 28; ++i) {
        const float x = 2.0f + i * 29.5f;
        bg.polygon({ Point(x, 96.0f), Point(x, 32.0f), Point(x + 9.0f, 22.0f),
                     Point(x + 17.0f, 32.0f), Point(x + 17.0f, 96.0f) },
                   Style().fill(rgb(242, 240, 230)));
        // 每块板的右侧暗边 + 板后阴影
        bg.line(x + 17.0f, 96.0f, x + 17.0f, 22.0f, Style().stroke(rgb(200, 198, 186)).width(1.6f));
        bg.rect(x + 20.0f, 58.0f, 5.0f, 78.0f, 0.0f, Style().fill(rgb(150, 200, 232)));
    }
    bg.rect(W / 2.0f, 54.0f, (float)W, 11.0f, 0.0f, Style().fill(rgb(230, 228, 216)));
    bg.rect(W / 2.0f, 80.0f, (float)W, 9.0f, 0.0f, Style().fill(rgb(214, 212, 200)));
    bg.rect(W / 2.0f, 89.0f, (float)W, 6.0f, 0.0f, Style().fill(rgb(196, 194, 182)));

    // ---- 泥土（整宽）----
    bg.rect(W / 2.0f, (96.0f + 470.0f) / 2, (float)W, 374.0f, 0.0f, Style().fill(rgb(160, 120, 78)));
    // 泥土的斑块与颗粒：深浅两种，撒一圈
    for (int i = 0; i < 260; ++i) {
        unsigned h = (unsigned)(i * 2654435761u);
        const float sx = (float)((h >> 5) % (unsigned)W);
        const float sy = 96.0f + (float)((h >> 15) % 372u);
        const bool inLawn = (sx > 92.0f && sx < 748.0f && sy > 92.0f && sy < 460.0f);
        if (inLawn) continue;
        const int v = (int)((h >> 24) % 26u);
        bg.ellipse(sx, sy, 5.0f + (float)((h >> 10) % 5u), 3.0f, 0.0f,
                   Style().fill(rgb((uint8_t)(150 + v), (uint8_t)(112 + v), (uint8_t)(72 + v))));
    }

    // ---- 草坪：底 + 斑块 + 密草 + 小花 ----
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            const float x0 = (float)(LAWN_X + c * CELL);
            const float y0 = (float)(LAWN_Y + r * CELL);
            const bool alt = ((r + c) & 1) != 0;
            bg.rect(x0, y0, (float)CELL, (float)CELL,
                    Style().fill(alt ? rgb(88, 140, 64) : rgb(78, 128, 58)));

            // 深浅斑块，打散格子的整齐感
            unsigned h = (unsigned)(r * 73856093) ^ (unsigned)(c * 19349663);
            for (int i = 0; i < 7; ++i) {
                h = h * 1664525u + 1013904223u;
                const float px = x0 + (float)((h >> 8) % (unsigned)CELL);
                h = h * 1664525u + 1013904223u;
                const float py = y0 + (float)((h >> 8) % (unsigned)CELL);
                const bool lighter = ((h >> 20) & 1u) != 0;
                bg.ellipse(px, py, 20.0f + (float)((h >> 12) % 14u), 12.0f + (float)((h >> 16) % 8u),
                           (float)((h >> 4) % 7u) * 0.12f,
                           Style().fill(lighter ? rgb(100, 156, 72, 66) : rgb(60, 108, 46, 58)));
            }
            // 密草：每格 5 丛
            for (int i = 0; i < 5; ++i) {
                h = h * 1664525u + 1013904223u;
                const float tx = x0 + (float)((h >> 8) % (unsigned)CELL);
                h = h * 1664525u + 1013904223u;
                const float ty = y0 + (float)((h >> 8) % (unsigned)CELL);
                tuft(bg, tx, ty, h, 8, alt ? rgb(104, 158, 74) : rgb(96, 148, 68));
                tuft(bg, tx + 2.0f, ty + 1.0f, h ^ 0x9E3779B9u, 4,
                     alt ? rgb(70, 120, 52) : rgb(64, 112, 48));
            }
            // 零星小花
            h = h * 1664525u + 1013904223u;
            if (((h >> 20) % 5u) == 0u) {
                const float fx = x0 + 10.0f + (float)((h >> 8) % (unsigned)(CELL - 20));
                const float fy = y0 + 10.0f + (float)((h >> 14) % (unsigned)(CELL - 20));
                bg.circle(fx, fy, 1.6f, Style().fill(rgb(246, 246, 220)));
                bg.circle(fx + 0.6f, fy - 0.5f, 0.9f, Style().fill(rgb(255, 238, 140)));
            }
        }
    }
    // 草坪外沿的暗边：让草坪「陷」进土里
    bg.rect((float)LAWN_X + LAWN_W / 2, (float)LAWN_Y - 2.0f, (float)LAWN_W, 4.0f,
            0.0f, Style().fill(rgb(122, 90, 58)));
    bg.rect((float)LAWN_X + LAWN_W / 2, (float)(LAWN_Y + LAWN_H) + 2.0f, (float)LAWN_W, 5.0f,
            0.0f, Style().fill(rgb(110, 82, 52)));
    bg.rect((float)LAWN_X - 2.0f, (float)LAWN_Y + LAWN_H / 2, 4.0f, (float)LAWN_H,
            0.0f, Style().fill(rgb(122, 90, 58)));

    // ---- 底部砖路 ----
    const float brickTop = 478.0f, brickH = 44.0f;
    bg.rect(W / 2.0f, brickTop + brickH / 2, (float)W, brickH, 0.0f, Style().fill(rgb(190, 158, 116)));
    for (int row = 0; row < 2; ++row) {
        const float y = brickTop + 11.0f + row * 22.0f;
        const float off = (row % 2) ? 16.0f : 0.0f;
        for (int i = 0; i < 26; ++i) {
            const float x = i * 32.0f + off;
            bg.rect(x + 15.0f, y, 30.0f, 20.0f, 0.0f,
                    Style().fill(rgb(200, 168, 126)).stroke(rgb(166, 134, 96)).width(1.5f));
        }
    }
    bg.rect(W / 2.0f, brickTop + brickH + 2.0f, (float)W, 5.0f, 0.0f, Style().fill(rgb(150, 118, 82)));

    // ---- 最下方草坡 ----
    bg.rect(W / 2.0f, 560.0f, (float)W, 90.0f, 0.0f, Style().fill(rgb(96, 164, 68)));
    for (int i = 0; i < 40; ++i) {
        unsigned h = (unsigned)(i * 2246822519u);
        const float tx = (float)((h >> 6) % (unsigned)W);
        const float ty = 528.0f + (float)((h >> 16) % 64u);
        tuft(bg, tx, ty, h, 7, rgb(112, 182, 80));
    }
}

void drawTopFence(Canvas& canvas) {
    canvas.rect(0, 0, (float)W, 92.0f, Style().fill(rgb(148, 204, 238)));
    // 栅栏板：一块块竖着的白板，顶部切角
    for (int i = 0; i < 27; ++i) {
        const float x = 6.0f + i * 30.0f;
        canvas.polygon({ Point(x, 92.0f), Point(x, 30.0f), Point(x + 9.0f, 20.0f),
                         Point(x + 18.0f, 30.0f), Point(x + 18.0f, 92.0f) },
                       Style().fill(rgb(240, 238, 228)));
        canvas.line(x + 18.0f, 92.0f, x + 18.0f, 20.0f, Style().stroke(rgb(206, 204, 192)).width(1.5f));
    }
    // 两道横档
    canvas.rect(W / 2.0f, 52.0f, (float)W, 11.0f, 0.0f, Style().fill(rgb(228, 226, 214)));
    canvas.rect(W / 2.0f, 76.0f, (float)W, 9.0f, 0.0f, Style().fill(rgb(214, 212, 202)));
}

// 草坪外围的泥土带 + 底部砖路
void drawLawnGround(Canvas& canvas) {
    // 泥土
    canvas.rect(W / 2.0f, (92.0f + 470.0f) / 2, (float)W, 378.0f,
                0.0f, Style().fill(rgb(158, 118, 78)));
    // 泥土上的小石子
    for (int i = 0; i < 24; ++i) {
        const unsigned h = (unsigned)(i * 2246822519u);
        const float sx = 92.0f + (float)((h >> 6) % 656u);
        const float sy = 96.0f + (float)((h >> 16) % 370u);
        if (sx > 96.0f && sx < 744.0f && sy > 96.0f && sy < 456.0f) continue;  // 别画到草坪上
        canvas.ellipse(sx, sy, 7.0f, 4.5f, Style().fill(rgb(140, 104, 68)));
    }

    // 底部砖路
    canvas.rect(W / 2.0f, 492.0f, (float)W, 46.0f, 0.0f, Style().fill(rgb(186, 154, 112)));
    for (int i = 0; i < 27; ++i) {
        const float x = i * 30.0f;
        canvas.line(x, 469.0f, x, 515.0f, Style().stroke(rgb(160, 128, 90)).width(2.0f));
    }
    canvas.line(0.0f, 492.0f, (float)W, 492.0f, Style().stroke(rgb(160, 128, 90)).width(2.0f));
    // 下方草地
    canvas.rect(W / 2.0f, 560.0f, (float)W, 90.0f, 0.0f, Style().fill(rgb(96, 166, 70)));
}

// 右上角的「菜单」按钮
void drawMenuButton(Canvas& canvas) {
    canvas.rect(736.0f, 34.0f, 96.0f, 34.0f, 0.0f,
                Style().fill(rgb(122, 78, 46)).stroke(rgb(70, 44, 26)).width(2.0f).radius(6.0f));
    canvas.textCentered(736, 25, "菜单", 17, rgb(238, 220, 186), FontStyle::Bold);
}

// 右下角的关卡进度条
void drawLevelBar(Canvas& canvas, const Game& g) {
    const float cx = 700.0f, cy = 554.0f;
    canvas.rect(cx, cy, 186.0f, 32.0f, 0.0f,
                Style().fill(rgb(72, 62, 52)).stroke(rgb(38, 30, 24)).width(2.0f).radius(8.0f));
    canvas.text(614, 546, "关卡 1-1", 14, rgb(238, 220, 186));

    // 进度条：从 690 到 786
    const float bw = 96.0f, bx0 = 690.0f;
    canvas.rect(bx0 + bw / 2.0f, cy, bw, 12.0f, 0.0f,
                Style().fill(rgb(44, 38, 32)).radius(6.0f));
    const int total = ZOMBIE_WAVES * ZOMBIE_PER_WAVE;
    const float ratio = (total > 0) ? (float)g.killed / (float)total : 0.0f;
    if (ratio > 0.02f) {
        const float w = bw * ratio;
        canvas.rect(bx0 + w / 2.0f, cy, w, 10.0f, 0.0f, Style().fill(rgb(126, 196, 92)).radius(5.0f));
    }
}

// 顶部卡槽：深红棕木框 + 金色太阳徽章（数字牌挂在框外）+ 一排种子纸卡
void drawSeedTray(Canvas& canvas, const Game& g) {
    const float px = 14.0f, py = 6.0f, pw = 772.0f, ph = 78.0f;

    // 外阴影
    canvas.rect(px + pw / 2 + 5.0f, py + ph / 2 + 6.0f, pw, ph, 0.0f,
                Style().fill(rgb(0, 0, 0, 80)).radius(14.0f));
    // 深红棕木框：外深线 + 主体 + 内亮边
    canvas.rect(px + pw / 2, py + ph / 2, pw, ph, 0.0f,
                Style().fill(rgb(120, 62, 40)).stroke(rgb(58, 26, 16)).width(4.0f).radius(14.0f));
    canvas.rect(px + pw / 2, py + ph / 2, pw - 10.0f, ph - 10.0f, 0.0f,
                Style().stroke(rgb(158, 92, 60)).width(2.0f).radius(11.0f));

    // ---- 太阳徽章：深底 + 金色太阳 ----
    const float bx = 54.0f, by = 42.0f;
    canvas.circle(bx, by, 28.0f, Style().fill(rgb(148, 88, 52)));
    canvas.circle(bx, by, 25.0f, Style().fill(rgb(52, 30, 18)).stroke(rgb(96, 54, 30)).width(2.0f));
    // 星芒：复用 drawGlow（和卡片上的造价太阳同一套，峰才尖）
    drawGlow(canvas, bx, by, 17.0f, rgb(255, 246, 150), rgb(240, 176, 40, 0),
             8, 1.30f, 0.0f);
    canvas.circle(bx, by, 7.5f, Style().fill(rgb(255, 236, 122)));
    canvas.circle(bx - 2.0f, by - 2.5f, 4.0f, Style().fill(rgb(255, 255, 246)));
    // ---- 数字牌：挂在木框下沿外 ----
    canvas.rect(bx, py + ph + 8.0f, 58.0f, 22.0f, 0.0f,
                Style().fill(rgb(236, 222, 182)).stroke(rgb(122, 96, 60)).width(2.0f).radius(5.0f));
    char sunText[32];
    std::snprintf(sunText, sizeof(sunText), "%d", g.sun);
    canvas.textCentered((int)bx, (int)(py + ph + 9.0f), sunText, 16, rgb(58, 44, 28), FontStyle::Bold);
}

// 种子纸卡：墨绿灰纸面 + 深色页眉 + 底部造价（原版的卡片就是这样偏冷色）
void drawCards(Canvas& canvas, const Game& g) {
    for (int i = 0; i < (int)PlantType::COUNT; ++i) {
        const PlantInfo& info = PLANTS[i];
        const float cw = 56.0f, ch = 62.0f;
        const float x = 96.0f + i * (cw + 7.0f);
        const float cx = x + cw / 2.0f;
        const float cy = 14.0f + ch / 2.0f;

        const bool affordable = g.sun >= info.cost;
        const bool ready = g.cardCd[i] <= 0.0f;
        const bool usable = affordable && ready;
        const bool chosen = (g.selected == i);

        // 投影 + 纸面
        canvas.rect(cx + 2.0f, cy + 3.0f, cw, ch, 0.0f, Style().fill(rgb(0, 0, 0, 60)).radius(3.0f));
        const Color paper = usable ? rgb(176, 190, 168) : rgb(150, 156, 146);
        canvas.rect(cx, cy, cw, ch, 0.0f,
                    Style().fill(paper).stroke(chosen ? rgb(150, 230, 110) : rgb(58, 68, 54))
                        .width(chosen ? 2.6f : 1.8f).radius(3.0f));

        // 页眉条（深墨绿）
        canvas.rect(cx, 14.0f + 7.0f, cw - 6.0f, 12.0f, 0.0f,
                    Style().fill(usable ? rgb(74, 92, 68) : rgb(88, 92, 84)).radius(2.0f));

        // 植物小像
        const float ix = cx, iy = 14.0f + 30.0f;
        if (usable) {
            if (i == (int)PlantType::Sunflower) {
                canvas.circle(ix, iy, 10.0f, Style().fill(rgb(248, 206, 86)));
                canvas.circle(ix, iy, 6.0f, Style().fill(rgb(150, 100, 56)));
                canvas.circle(ix - 2.0f, iy - 1.5f, 1.2f, Style().fill(rgb(40, 30, 20)));
                canvas.circle(ix + 2.0f, iy - 1.5f, 1.2f, Style().fill(rgb(40, 30, 20)));
            } else if (i == (int)PlantType::Peashooter) {
                canvas.circle(ix - 2.0f, iy, 9.0f, Style().fill(rgb(132, 200, 106)));
                canvas.rect(ix + 7.0f, iy, 8.0f, 8.0f, 0.0f, Style().fill(rgb(100, 164, 82)).radius(4.0f));
                canvas.circle(ix - 4.0f, iy - 2.0f, 1.3f, Style().fill(rgb(40, 62, 36)));
            } else {
                canvas.rect(ix, iy, 22.0f, 26.0f, 0.0f,
                            Style().fill(rgb(214, 176, 116)).stroke(rgb(140, 104, 60)).width(1.4f).radius(9.0f));
                canvas.circle(ix - 3.5f, iy - 1.5f, 1.3f, Style().fill(rgb(60, 40, 24)));
                canvas.circle(ix + 3.5f, iy - 1.5f, 1.3f, Style().fill(rgb(60, 40, 24)));
            }
        } else {
            canvas.circle(ix, iy, 10.0f, Style().fill(rgb(132, 136, 128)));
        }

        // 底部造价：带星芒的小太阳 + 数字
        // 半径只有 9px，一屏三张卡也就几百像素 —— 直接复用 drawGlow
        const float scx = x + 12.0f, scy = 14.0f + ch - 9.0f;
        if (affordable) {
            drawGlow(canvas, scx, scy, 9.0f, rgb(255, 240, 140), rgb(240, 176, 40, 0),
                     8, 1.15f, 0.0f);
            canvas.circle(scx, scy, 3.8f, Style().fill(rgb(255, 228, 100)));
            canvas.circle(scx - 1.1f, scy - 1.2f, 1.9f, Style().fill(rgb(255, 252, 214)));
        } else {
            canvas.circle(scx, scy, 4.0f, Style().fill(rgb(140, 140, 130)));
        }
        char cost[16];
        std::snprintf(cost, sizeof(cost), "%d", info.cost);
        canvas.text((int)(x + 22.0f), 14.0f + ch - 15.0f, cost, 12,
                    usable ? rgb(40, 50, 36) : rgb(96, 100, 92), FontStyle::Bold);

        // 冷却遮罩：从下往上退
        if (!ready) {
            const float ratio = g.cardCd[i] / info.cooldown;
            const float mh = ch * ratio;
            canvas.rect(cx, 14.0f + ch - mh / 2.0f, cw, mh, 0.0f,
                        Style().fill(rgb(16, 20, 16, 140)).radius(3.0f));
        }
    }
}

// 种子纸卡：浅纸面 + 深边框 + 顶部页眉 + 底部造价条

// 左边的房子：木板墙 + 屋檐 + 窗 + 门
void drawHouse(Canvas& canvas) {
    const float hx = 96.0f;          // 草坪左边界

    // 墙：木板底
    canvas.rect(0.0f, 96.0f, hx, 364.0f, 0.0f, Style().fill(rgb(104, 78, 58)));
    // 木板缝：几条横线，比纯色块有质感
    for (int i = 0; i < 9; ++i) {
        const float y = 108.0f + i * 40.0f;
        canvas.line(0.0f, y, hx, y, Style().stroke(rgb(84, 62, 46)).width(2.0f));
    }
    // 屋檐：一条从左上到右上的斜坡，盖住墙顶
    canvas.polygon({ Point(0.0f, 96.0f), Point(hx + 16.0f, 62.0f), Point(hx + 16.0f, 96.0f) },
                   Style().fill(rgb(64, 46, 36)));
    canvas.rect(hx * 0.5f, 96.0f, hx + 16.0f, 8.0f, 0.0f, Style().fill(rgb(48, 34, 26)));

    // 窗：暖光
    canvas.rect(34.0f, 190.0f, 40.0f, 46.0f, 0.0f,
                Style().fill(rgb(255, 224, 150, 230)).stroke(rgb(58, 40, 30)).width(3.0f).radius(4.0f));
    canvas.line(54.0f, 190.0f, 54.0f, 236.0f, Style().stroke(rgb(58, 40, 30)).width(2.0f));
    canvas.line(34.0f, 213.0f, 74.0f, 213.0f, Style().stroke(rgb(58, 40, 30)).width(2.0f));

    // 门
    canvas.rect(hx - 26.0f, 372.0f, 44.0f, 88.0f, 0.0f,
                Style().fill(rgb(58, 40, 30)).radius(6.0f));
    canvas.circle(hx - 8.0f, 416.0f, 3.0f, Style().fill(rgb(210, 180, 110)));
    // 台阶
    canvas.rect(hx - 34.0f, 460.0f, 56.0f, 9.0f, 0.0f, Style().fill(rgb(126, 102, 78)));
    canvas.rect(hx - 40.0f, 469.0f, 68.0f, 7.0f, 0.0f, Style().fill(rgb(104, 84, 64)));
}


void draw(Canvas& canvas, const Game& g, float t) {
    // ---- 界面分派 ----
    if (g.screen == Screen::Menu) { drawMenu(canvas, g.menuHover, t); return; }
    if (g.screen == Screen::Help) { drawHelp(canvas); return; }


    // 静态背景烘一次，之后每帧只 blit —— 草地可以画到几千笔而不影响帧率
    static Canvas bgCanvas(W, H, rgb(0, 0, 0));
    static bool bgBuilt = false;
    if (!bgBuilt) {

        buildBackground(bgCanvas);
        bgBuilt = true;
    }
    canvas.blit(bgCanvas, 0, 0);
    drawSeedTray(canvas, g);
    drawCards(canvas, g);
    drawMenuButton(canvas);
    drawLevelBar(canvas, g);


    // 植物：按格子顺序画，后面的自然压住前面的
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (!g.occupied[r][c]) continue;
            const Plant& p = g.grid[r][c];
            const float cx = cellCX(c), cy = cellCY(r);

            // 种植动画：0.35 秒内从土里升起，带一圈扩散的土花
            const float born = (p.born < 0.35f) ? p.born / 0.35f : 1.0f;
            const float ease = 1.0f - (1.0f - born) * (1.0f - born);
            const float rise = (1.0f - ease) * 16.0f;
            if (born < 1.0f) {
                const float k = 1.0f - born;
                canvas.ellipse(cx, cy + 22.0f, 30.0f + k * 26.0f, 9.0f + k * 7.0f,
                               Style().fill(rgb(120, 96, 60, (int)(120 * k))));
            }
            const float py = cy + rise;

            if (p.type == PlantType::Sunflower) {
                drawSunflower(canvas, cx, py, t);
            } else if (p.type == PlantType::Peashooter) {
                // 开火后 0.15 秒内算后坐
                const float recoil = (p.timer > SHOOT_EVERY - 0.15f) ? 1.0f
                                   : (p.timer > SHOOT_EVERY - 0.30f) ? 0.5f : 0.0f;
                drawPeashooter(canvas, cx, py, t, recoil);
            } else {
                const float ratio = p.hp / (float)PLANTS[(int)p.type].hp;
                drawWallnut(canvas, cx, py, ratio, t);
            }

            if (p.hp < (float)PLANTS[(int)p.type].hp) {
                const float ratio = p.hp / (float)PLANTS[(int)p.type].hp;
                canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f, 5.0f, Style().fill(pal::faint));
                canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f * ratio, 5.0f, Style().fill(pal::target));
            }
        }
    }

    // 豌豆：小圆 + 高光，加一点点拖尾感
    for (const Pea& p : g.peas) {
        const float py = cellCY(p.row) - 6.0f;
        canvas.circle(p.x, py, 6.5f, Style().fill(rgb(150, 220, 120, 255)));
        canvas.circle(p.x - 1.5f, py - 2.0f, 2.5f, Style().fill(rgb(210, 245, 190, 255)));
    }

    // 僵尸：受击闪白；死亡时整体下沉并淡出
    for (const Zombie& z : g.zombies) {
        const float zy = cellCY(z.row);
        if (z.dying > 0.0f) {
            // 画到临时画布再按 alpha 混合，才有真正的整体淡出
            const float k = 1.0f - z.dying / 0.45f;
            static Canvas tmp(80, 110, rgb(0, 0, 0, 0));
            tmp.clear(rgb(0, 0, 0, 0));
            // 关键：临时画布以 (40,55) 为中心，坐标也要搬过去，否则画在画布外
            Zombie zz = z; zz.dying = 0.0f; zz.flash = 0.0f; zz.x = 40.0f;
            drawZombie(tmp, zz, 55.0f + k * 12.0f);
            canvas.blend(tmp, (int)(z.x - 40.0f), (int)(zy - 55.0f), (int)(255.0f * (1.0f - k)));
        } else {
            drawZombie(canvas, z, zy);
            if (z.flash > 0.0f) {
                const int a = (int)(z.flash / 0.12f * 140.0f);
                canvas.circle(z.x, zy - 20.0f, 22.0f, Style().fill(rgb(255, 255, 255, a)));
            }
        }
    }

    // 收集特效：阳光飞向顶部计数，边飞边缩小
    for (const FlySun& f : g.flySuns) {
        const float k = f.t;
        const float fx = f.x + (430.0f - f.x) * k;
        const float fy = f.y + (27.0f - f.y) * k;
        const float s = 1.0f - 0.55f * k;
        canvas.circle(fx, fy, 14.0f * s, Style().fill(rgb(255, 226, 132, (int)(220 * (1.0f - k * 0.5f)))));
        canvas.circle(fx - 2.0f * s, fy - 2.0f * s, 7.0f * s, Style().fill(rgb(255, 250, 210)));
    }

    for (const Sun& s : g.suns) drawSunToken(canvas, s.x, s.y, t);

    if (g.selected >= 0) {
        char tip[96];
        std::snprintf(tip, sizeof(tip), "点击草坪放下 %s（再点一次卡片可取消）",
                      PLANTS[g.selected].name);
        canvas.textCentered(W / 2, HINT_Y, tip, 14, pal::playerLit);
    } else {
        canvas.textCentered(W / 2, HINT_Y,
                            "点卡片选植物，点草坪种下去；天上掉的阳光点一下收走", 14, pal::dim);
    }

    if (g.lost || g.won) {
        canvas.rect(0, 0, (float)W, (float)H, Style().fill(rgb(0, 0, 0, 192)));
        canvas.textCentered(W / 2, H / 2 - 30, g.won ? "守住了！" : "僵尸进屋了…", 44,
                            g.won ? pal::player : pal::target, FontStyle::Bold);
        canvas.textCentered(W / 2, H / 2 + 30, "按 R 重新开始", 18, pal::dim);
    }
}
