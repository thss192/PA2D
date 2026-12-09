// PA2D 示例：登月舱
//
// 玩法：空格点火向上推，← → 左右平移。燃料有限，要轻手轻脚落到平台上。
//       落地时竖直速度和横向速度都要足够小，否则算坠毁。
//
// 这个示例想讲两件事：
//     1. 二维的受力积分。和像素鸟的一维版本一样，只是多了一个 x 方向：
//            推力按方向分解成 (fx, fy)
//            速度 += 加速度 * dt          （重力 + 推力 + 一点空气阻力）
//            位置 += 速度 * dt
//        注意推力的方向要和画面上的方向一致 —— 这里"向上"是负 y。
//
//     2. 软着陆判定不是"碰到地面就算成功"。要同时满足：
//            触地时 |竖直速度| 足够小
//            触地时 |横向速度| 足够小
//            落点在平台范围内
//        三个条件缺一不可，这也是真实登月舱的逻辑。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const float GROUND_Y = 520.0f;           // 地面高度

    const float GRAVITY = 130.0f;            // 重力加速度（像素/秒²）
    const float THRUST_MAIN = 320.0f;        // 主推力（向上）
    const float THRUST_SIDE = 150.0f;        // 侧向推力
    const float DRAG = 0.35f;                // 空气阻力系数（每秒衰减比例）

    const float LANDER_W = 34.0f, LANDER_H = 30.0f;

    // 软着陆的判定阈值
    const float SAFE_VY = 95.0f;             // 竖直速度上限
    const float SAFE_VX = 65.0f;             // 横向速度上限

    const float FUEL_START = 100.0f;         // 燃料（0~100）
    const float FUEL_BURN = 34.0f;           // 每秒消耗

    // ==================== 状态 ====================
    struct Pad {                              // 着陆平台
        float x, w;                           // 左边缘和宽度
        float bonus;                          // 落上去额外加分（平台越窄越值钱）
    };

    struct Game {
        float x = 0, y = 0;
        float vx = 0, vy = 0;
        float fuel = FUEL_START;
        bool  thrusting = false;
        bool  done = false;                   // 结束（成功或坠毁）
        bool  success = false;
        float time = 0.0f;
        int   score = 0;
        int   level = 1;

        std::vector<Pad> pads;
        std::vector<std::pair<float, float>> stars;   // 星空，纯装饰

        void reset() {
            x = 120.0f;
            y = 90.0f;
            vx = 55.0f + (float)(std::rand() % 40);    // 给一点初始横向速度，逼玩家修正
            vy = 10.0f;
            fuel = FUEL_START;
            time = 0.0f;
            thrusting = false;
            done = false;
            success = false;

            // 平台：中间放一个宽的，两边放窄的
            pads.clear();
            pads.push_back({ 540.0f, 150.0f, 100.0f });
            pads.push_back({ 200.0f, 90.0f, 200.0f });
            pads.push_back({ 700.0f, 60.0f, 300.0f });

            // 星空只生成一次，位置固定
            if (stars.empty()) {
                for (int i = 0; i < 70; ++i)
                    stars.push_back({ (float)(std::rand() % W), (float)(std::rand() % (int)GROUND_Y) });
            }
        }

        // 落在哪个平台上？没落在平台上返回 nullptr
        const Pad* padUnder() const {
            for (const Pad& p : pads)
                if (x > p.x && x < p.x + p.w) return &p;
            return nullptr;
        }

        void update(float dt, const Input& in) {
            if (done) return;
            time += dt;

            // ---- 输入：推力 ----
            const bool main = in.keyDown(0x20);                      // 空格：向上
            const bool left = in.keyDown(0x25) || in.keyDown(0x41);  // ← / A
            const bool right = in.keyDown(0x27) || in.keyDown(0x44); // → / D

            thrusting = main && fuel > 0.0f;

            float fx = 0.0f;
            float fy = GRAVITY;                                      // 重力始终向下（+y）

            if (thrusting) {
                fy -= THRUST_MAIN;                                   // 向上是负 y
                fuel = std::max(0.0f, fuel - FUEL_BURN * dt);
            }
            if (fuel > 0.0f) {
                if (left) { fx -= THRUST_SIDE; fuel = std::max(0.0f, fuel - FUEL_BURN * 0.5f * dt); }
                if (right) { fx += THRUST_SIDE; fuel = std::max(0.0f, fuel - FUEL_BURN * 0.5f * dt); }
            }

            // ---- 积分 ----
            vx += fx * dt;
            vy += fy * dt;

            // 空气阻力：速度按比例衰减，让手感不至于太飘
            const float damp = std::max(0.0f, 1.0f - DRAG * dt);
            vx *= damp;
            vy *= damp;

            x += vx * dt;
            y += vy * dt;

            // ---- 左右边界 ----
            if (x < LANDER_W * 0.5f) { x = LANDER_W * 0.5f; vx = std::max(0.0f, vx); }
            if (x > W - LANDER_W * 0.5f) { x = (float)W - LANDER_W * 0.5f; vx = std::min(0.0f, vx); }

            // ---- 触地判定 ----
            if (y + LANDER_H * 0.5f >= GROUND_Y) {
                y = GROUND_Y - LANDER_H * 0.5f;

                const Pad* pad = padUnder();
                const bool softEnough = std::abs(vy) < SAFE_VY && std::abs(vx) < SAFE_VX;

                done = true;
                success = (pad != nullptr) && softEnough;

                if (success) {
                    score += 500 + (int)pad->bonus;
                    // 落地姿态越好奖励越高
                    score += (int)((SAFE_VY - std::abs(vy)) * 2.0f);
                    ++level;
                }
                vy = 0;
                vx = 0;
            }

            // ---- 燃料耗尽且落不下去（飞太高）就不算结束，继续下落 ----
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(0xFF0A0B12);

        // ---- 星空 ----
        for (const auto& s : g.stars)
            canvas.circle(s.first, s.second, 1.2f, Style().fill(0x55CDD6F4));

        // ---- 地面 ----
        canvas.rect(0.0f, GROUND_Y, (float)W, (float)(H - GROUND_Y),
            Style().fill(0xFF14151F));
        canvas.line(0.0f, GROUND_Y, (float)W, GROUND_Y,
            Style().stroke(0xFF2A2B3C).width(2));

        // ---- 平台 ----
        for (const Pad& p : g.pads) {
            // 平台本体：一条厚实的亮色条
            canvas.rect(p.x, GROUND_Y - 7.0f, p.w, 9.0f,
                Style().fill(pal::reward).radius(4));
            // 顶部再压一条更亮的边，看起来有厚度
            canvas.rect(p.x + 3.0f, GROUND_Y - 7.0f, p.w - 6.0f, 2.0f,
                Style().fill(0xFFFFF3C4).radius(1));
            // 中心刻度
            canvas.rect(p.x + p.w * 0.5f - 1.5f, GROUND_Y - 15.0f, 3.0f, 8.0f,
                Style().fill(0x88F9E2AF));
        }

        // ---- 尾焰 ----
        if (g.thrusting && !g.done) {
            const float len = 16.0f + 8.0f * std::sin(g.time * 40.0f);
            canvas.triangle(g.x - 8.0f, g.y + LANDER_H * 0.5f,
                            g.x + 8.0f, g.y + LANDER_H * 0.5f,
                            g.x, g.y + LANDER_H * 0.5f + len,
                            Style().fill(0xFFF9E2AF));
        }

        // ---- 登月舱：一个梯形舱体 + 两条腿 ----
        const uint32_t bodyColor = g.done ? (g.success ? pal::player : pal::target) : pal::text;
        const float halfW = LANDER_W * 0.5f;
        const float halfH = LANDER_H * 0.5f;
        canvas.polygon({
            { g.x - halfW * 0.62f, g.y - halfH },       // 上左
            { g.x + halfW * 0.62f, g.y - halfH },       // 上右
            { g.x + halfW,        g.y + halfH },        // 下右
            { g.x - halfW,        g.y + halfH }         // 下左
        }, Style().fill(bodyColor));

        // 舱口
        canvas.circle(g.x, g.y - halfH * 0.25f, 4.5f, Style().fill(0xFF0A0B12));

        // 支腿
        canvas.line(g.x - halfW, g.y + halfH, g.x - halfW - 5.0f, g.y + halfH + 8.0f,
            Style().stroke(bodyColor).width(3));
        canvas.line(g.x + halfW, g.y + halfH, g.x + halfW + 5.0f, g.y + halfH + 8.0f,
            Style().stroke(bodyColor).width(3));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "登月舱", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "空格 点火 · ← → 平移 · R 重来", 11, pal::dim);

        // 燃料条
        const float barX = 470.0f, barW = 140.0f;
        canvas.rect(barX, 22.0f, barW, 12.0f, Style().fill(0xFF23242F).radius(6));
        canvas.rect(barX, 22.0f, barW * (g.fuel / FUEL_START), 12.0f,
            Style().fill(g.fuel > 30.0f ? pal::player : pal::target).radius(6));
        canvas.text((int)barX, 40, "燃料", 11, pal::dim);

        // 速度读数：超阈值就变红，玩家一眼能知道还差多少
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%.0f", std::abs(g.vy));
        canvas.textCentered(656, 26, buf, 18,
            std::abs(g.vy) < SAFE_VY ? pal::text : pal::target, FontStyle::Bold);
        canvas.textCentered(656, 46, "竖速", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%.0f", std::abs(g.vx));
        canvas.textCentered(720, 26, buf, 18,
            std::abs(g.vx) < SAFE_VX ? pal::text : pal::target, FontStyle::Bold);
        canvas.textCentered(720, 46, "横速", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.textCentered(776, 26, buf, 18, pal::reward, FontStyle::Bold);
        canvas.textCentered(776, 46, "分", 11, pal::dim);

        // ---- 结束 ----
        if (g.done) {
            canvas.rect((float)W / 2 - 180, (float)H / 2 - 76, 360, 152,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));

            canvas.textCentered(W / 2, H / 2 - 30,
                g.success ? "稳稳落地" : "坠毁", 32,
                g.success ? pal::player : pal::target, FontStyle::Bold);

            if (!g.success) {
                const bool onPad = (g.padUnder() != nullptr);
                canvas.textCentered(W / 2, H / 2 + 8,
                    onPad ? "速度太快了" : "没落在平台上", 15, pal::text);
            }
            canvas.textCentered(W / 2, H / 2 + 48, "按 R 再试一次", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Lander · PA2D");
    Canvas canvas(W, H, 0xFF0A0B12);

    std::srand(31);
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