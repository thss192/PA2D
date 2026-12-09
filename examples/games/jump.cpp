// PA2D 示例：平台跳跃
//
// 玩法：← → 或 A/D 跑动，空格跳。吃到金币、走到旗子处过关。
//
// 这个示例想讲两件事：
//     1. AABB 碰撞（两个矩形相交）。真正需要判断的只有：
//            a.x < b.x + b.w  &&  a.x + a.w > b.x
//            a.y < b.y + b.h  &&  a.y + a.h > b.y
//        四个条件同时成立就相交。
//
//     2. 「只在从上方落下来时才算站上去」。如果简单地把"碰到平台"当成
//        "站在平台上"，那从下面跳起来撞到平台底部时会被粘住，手感很怪。
//        正确做法是比较上一帧的脚底位置：只有上一帧还在平台上方、
//        这一帧穿过去了，才是落地。
//
// 关卡里加了几处断开的落脚点，逼你用到跳跃。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int WORLD_W = 1800;                // 关卡比屏幕宽，靠镜头跟随
    const float GROUND_Y = 520.0f;

    const float PLAYER_W = 26.0f, PLAYER_H = 36.0f;
    const float RUN_SPEED = 300.0f;
    const float JUMP_SPEED = 560.0f;
    const float GRAVITY = 1500.0f;
    const float MAX_FALL = 900.0f;

    const float COIN_R = 9.0f;

    // ==================== 关卡 ====================
    struct Platform { float x, y, w, h; };
    struct Coin { float x, y; bool taken = false; };

    // 平台：地面切成几段，中间留缺口；上面再加一些浮空平台
    const Platform PLATFORMS[] = {
        { 0,     GROUND_Y, 420, 80 },
        { 500,   GROUND_Y, 320, 80 },
        { 900,   GROUND_Y, 260, 80 },
        { 1240,  GROUND_Y, 560, 80 },

        { 300,   420, 120, 20 },
        { 560,   360, 110, 20 },
        { 780,   300, 110, 20 },
        { 1000,  380, 130, 20 },
        { 1260,  320, 120, 20 },
        { 1450,  420, 120, 20 },
    };
    const int PLATFORM_COUNT = sizeof(PLATFORMS) / sizeof(PLATFORMS[0]);

    const float COIN_POS[][2] = {
        { 340, 380 }, { 600, 320 }, { 820, 260 }, { 1050, 340 },
        { 1300, 280 }, { 1500, 380 }, { 700, 160 }, { 1150, 160 },
    };
    const int COIN_COUNT = sizeof(COIN_POS) / sizeof(COIN_POS[0]);

    const float GOAL_X = 1700.0f;

    // ==================== 状态 ====================
    struct Game {
        float x = 80.0f, y = GROUND_Y - PLAYER_H;
        float vx = 0.0f, vy = 0.0f;
        bool  onGround = false;
        float camX = 0.0f;

        std::vector<Coin> coins;
        int  got = 0;
        int  total = 0;
        bool won = false;

        void reset() {
            x = 80.0f;
            y = GROUND_Y - PLAYER_H;
            vx = vy = 0.0f;
            onGround = false;
            camX = 0.0f;
            won = false;
            got = 0;

            coins.clear();
            for (int i = 0; i < COIN_COUNT; ++i)
                coins.push_back({ COIN_POS[i][0], COIN_POS[i][1] });
            total = COIN_COUNT;
        }

        // AABB：两个矩形是否相交
        static bool overlaps(float ax, float ay, float aw, float ah,
                             float bx, float by, float bw, float bh) {
            return ax < bx + bw && ax + aw > bx &&
                   ay < by + bh && ay + ah > by;
        }

        void update(float dt, const Input& in) {
            if (won) return;

            // ---- 水平输入 ----
            float dir = 0.0f;
            if (in.keyDown(0x25) || in.keyDown(0x41)) dir -= 1.0f;   // ← / A
            if (in.keyDown(0x27) || in.keyDown(0x44)) dir += 1.0f;   // → / D
            vx = dir * RUN_SPEED;

            // ---- 跳 ----
            if (onGround && in.keyPressed(0x20)) {                  // 空格
                vy = -JUMP_SPEED;
                onGround = false;
            }

            // ---- 重力 ----
            vy = std::min(MAX_FALL, vy + GRAVITY * dt);

            // ---- 水平移动（一般平台跳跃还要处理撞墙，这里场景里没有竖墙）----
            x += vx * dt;
            x = std::clamp(x, 0.0f, (float)WORLD_W - PLAYER_W);

            // ---- 竖直移动 + 落地判定 ----
            const float prevBottom = y + PLAYER_H;      // 上一帧的脚底
            y += vy * dt;
            onGround = false;

            if (vy > 0.0f) {                            // 只有下落时才会落地
                for (int i = 0; i < PLATFORM_COUNT; ++i) {
                    const Platform& p = PLATFORMS[i];
                    if (!overlaps(x, y, PLAYER_W, PLAYER_H, p.x, p.y, p.w, p.h)) continue;
                    // 关键：上一帧的脚底还在平台上方，这一帧才穿进去
                    if (prevBottom > p.y + 1.0f) continue;

                    y = p.y - PLAYER_H;                 // 贴到平台顶面
                    vy = 0.0f;
                    onGround = true;
                    break;
                }
            }

            // ---- 掉出世界 ----
            if (y > (float)H + 200.0f) {
                x = 80.0f;
                y = GROUND_Y - PLAYER_H;
                vy = 0.0f;
            }

            // ---- 吃金币 ----
            for (Coin& c : coins) {
                if (c.taken) continue;
                if (overlaps(x, y, PLAYER_W, PLAYER_H,
                             c.x - COIN_R, c.y - COIN_R, COIN_R * 2, COIN_R * 2)) {
                    c.taken = true;
                    ++got;
                }
            }

            // ---- 到终点 ----
            if (x + PLAYER_W > GOAL_X) won = true;

            // ---- 镜头跟随（夹在世界范围内）----
            camX = std::clamp(x + PLAYER_W * 0.5f - W * 0.5f, 0.0f, (float)WORLD_W - W);
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(0xFF14151F);

        // 远处背景：一层淡色山形，制造景深
        for (int i = 0; i < 8; ++i) {
            const float bx = i * 280.0f - g.camX * 0.35f;
            canvas.triangle(bx, GROUND_Y, bx + 130.0f, GROUND_Y - 130.0f,
                            bx + 260.0f, GROUND_Y, Style().fill(0xFF1A1B27));
        }

        // ---- 平台 ----
        for (int i = 0; i < PLATFORM_COUNT; ++i) {
            const Platform& p = PLATFORMS[i];
            canvas.rect(p.x - g.camX, p.y, p.w, p.h, Style().fill(0xFF34364A).radius(4));
            // 顶面高光，看得出可以站
            canvas.rect(p.x - g.camX, p.y, p.w, 3.0f, Style().fill(pal::extra).radius(2));
        }

        // ---- 金币 ----
        for (const Coin& c : g.coins) {
            if (c.taken) continue;
            canvas.circle(c.x - g.camX, c.y, COIN_R, Style().fill(pal::reward));
            canvas.circle(c.x - g.camX, c.y, COIN_R * 0.45f, Style().fill(0xFFFFF3C4));
        }

        // ---- 终点旗 ----
        canvas.line(GOAL_X - g.camX, GROUND_Y - 120.0f, GOAL_X - g.camX, GROUND_Y,
            Style().stroke(pal::text).width(3));
        canvas.triangle(GOAL_X - g.camX, GROUND_Y - 120.0f,
                        GOAL_X - g.camX + 44.0f, GROUND_Y - 104.0f,
                        GOAL_X - g.camX, GROUND_Y - 88.0f,
                        Style().fill(pal::player));

        // ---- 玩家 ----
        canvas.rect(g.x - g.camX, g.y, PLAYER_W, PLAYER_H,
            Style().fill(pal::player).radius(6));
        // 眼睛：朝哪边跑就看哪边
        const float eyeX = g.x - g.camX + (g.vx >= 0 ? PLAYER_W * 0.62f : PLAYER_W * 0.28f);
        canvas.circle(eyeX, g.y + PLAYER_H * 0.32f, 3.2f, Style().fill(pal::surface));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "平台跳跃", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "← → 跑动 · 空格跳", 11, pal::dim);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d / %d", g.got, g.total);
        canvas.textCentered(640, 26, buf, 20, pal::reward, FontStyle::Bold);
        canvas.textCentered(640, 46, "金币", 11, pal::dim);

        // 进度条：放在最右侧，和金币数字分开，别叠在一起
        const float prog = std::clamp(g.x / GOAL_X, 0.0f, 1.0f);
        canvas.rect(700.0f, 22.0f, 80.0f, 8.0f, Style().fill(0xFF23242F).radius(4));
        canvas.rect(700.0f, 22.0f, 80.0f * prog, 8.0f,
            Style().fill(pal::player).radius(4));
        canvas.textCentered(740, 46, "进度", 11, pal::dim);

        // ---- 过关 ----
        if (g.won) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 24, "到达终点", 30, pal::player, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "金币 %d / %d", g.got, g.total);
            canvas.textCentered(W / 2, H / 2 + 14, buf, 16, pal::text);
            canvas.textCentered(W / 2, H / 2 + 44, "按 R 再跑一次", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Jump · PA2D");
    Canvas canvas(W, H, 0xFF14151F);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x52)) g.reset();     // R
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}