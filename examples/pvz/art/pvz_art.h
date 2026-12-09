#pragma once

// PA2D 示例：植物大战僵尸 —— 绘制接口
//
// 所有「画什么」都在 pvz_art.cpp 里实现；这里只列签名。
// 主文件不需要知道画笔怎么落，只需要知道调用什么。

#include "../pvz_defs.h"

#include <cmath>

// ---- 颜色小工具：没有渐变 API，靠深浅和半透明堆 ----
// 注意 Color 的构造函数是 (a, r, g, b)，按 RGB 顺序写会得到一团紫色，
// 所以统一走 rgb()，参数顺序按直觉走。
inline Color rgb(int r, int g, int b, int a = 255) {
    return Color((uint8_t)a, (uint8_t)r, (uint8_t)g, (uint8_t)b);
}

inline Color mixColor(const Color& a, const Color& b, float t) {
    return Color((uint8_t)(a.a + (b.a - a.a) * t),
                 (uint8_t)(a.r + (b.r - a.r) * t),
                 (uint8_t)(a.g + (b.g - a.g) * t),
                 (uint8_t)(a.b + (b.b - a.b) * t));
}

inline Color lift(const Color& c, float k)  { return mixColor(c, Color(255, 255, 255, 255), k); }
inline Color shade(const Color& c, float k) { return mixColor(c, Color(0, 0, 0, 255), k); }

// 眨眼：每 period 秒眨一次，闭眼只持续 0.11 秒。
// phase 让不同个体的节奏错开，不然一片植物会同时眨眼。
inline bool blinking(float t, float phase, float period = 3.6f) {
    const float x = std::fmod(t + phase, period);
    return x < 0.11f;
}

void softSphere(Canvas& canvas, float cx, float cy, float r, const Color& base, const Color& outline);
void cuteEyes(Canvas& canvas, float cx, float cy, float gap, float r, bool blink);
void blush(Canvas& canvas, float cx, float cy, float gap, float w, float h);
void softShadow(Canvas& canvas, float cx, float cy, float w, float h);
void smile(Canvas& canvas, float cx, float cy, float r, float thickness);
void drawSunflower(Canvas& canvas, float cx, float cy, float t);
void drawPeashooter(Canvas& canvas, float cx, float cy, float t, float recoil);
void drawWallnut(Canvas& canvas, float cx, float cy, float hpRatio, float t);
void drawZombie(Canvas& canvas, const Zombie& z, float cy);
void drawGlow(Canvas& canvas, float centerX, float centerY, float radius, const Color& inner, const Color& outer, int rays, float rayStrength, float rayPhase);
void drawSunToken(Canvas& canvas, float x, float y, float t);
void drawSkull(Canvas& canvas, float cx, float cy, float scale);
void drawLawn(Canvas& canvas, float t);
void drawTombstone(Canvas& canvas, float cx, float cy, float w, float h, bool lit);
void drawWoodSign(Canvas& canvas, float cx, float cy, float w, float h, bool lit);
void drawDeadTree(Canvas& canvas, float x, float baseY, float h, float lean);
void drawZombieHand(Canvas& canvas, float x, float y);
void drawCloud(Canvas& canvas, float x, float y, float s, uint8_t alpha);
void drawMenu(Canvas& canvas, int hovered, float t);
void drawHelp(Canvas& canvas);
void tuft(Canvas& canvas, float x, float y, uint32_t seed, int blades, const Color& c);
void buildBackground(Canvas& bg);
void drawTopFence(Canvas& canvas);
void drawLawnGround(Canvas& canvas);
void drawMenuButton(Canvas& canvas);
void drawLevelBar(Canvas& canvas, const Game& g);
void drawSeedTray(Canvas& canvas, const Game& g);
void drawHouse(Canvas& canvas);
void drawCards(Canvas& canvas, const Game& g);
void draw(Canvas& canvas, const Game& g, float t);
