// PA2D 示例：像素鸟
//
// 玩法：按空格（或点击）拍一下翅膀，穿过管道缝隙。撞到管道或掉到地上结束。
//
// 这个示例想讲三件事：
//     1. 物理积分：速度 += 加速度 * dt，位置 += 速度 * dt
//        —— 用 dt 而不是固定步长，帧率高低手感才一致。
//     2. 障碍物滚动：管道只是 x 一直减小，跑出屏幕就从右边重新放一根。
//     3. 碰撞判定：把鸟当成一个圆，和管道矩形做「圆 vs 矩形」判定。
//
// 配色只用两个颜色：鸟是画面里唯一的有彩色，管道是中性的灰，
// 这样视线天然落在鸟身上。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstdlib>

using namespace pa2d;

namespace {

    // ---------------- 场地 ----------------
    const int W = 800, H = 600;

    const float GROUND_Y = 540.0f;           // 地面高度
    const float BIRD_X = 200.0f;             // 鸟固定在这个 x（世界在它左边滚过）
    const float BIRD_R = 17.0f;              // 鸟的半径

    const float GRAVITY = 1500.0f;           // 重力加速度（像素/秒²）
    const float FLAP = -430.0f;              // 拍一下翅膀给的初速度（向上为负）
    const float MAX_FALL = 620.0f;           // 下落速度上限，免得掉得太快

    const float PIPE_W = 76.0f;              // 管道宽度
    const float PIPE_GAP = 170.0f;           // 缝隙高度
    const float PIPE_SPACING = 300.0f;       // 相邻两根管道的水平间距
    const float PIPE_SPEED = 190.0f;         // 向左滚动的速度（像素/秒）
    const int   PIPE_COUNT = 4;              // 屏幕上维持几根

    // ---------------- 状态 ----------------
    struct Pipe {
        float x = 0.0f;                      // 左边缘
        float gapY = 0.0f;                   // 缝中心
        bool  passed = false;                // 是否已经计过分
    };

    struct Game {
        float birdY = 0.0f;
        float birdVy = 0.0f;
        float groundOffset = 0.0f;           // 地面滚动偏移，纯装饰
        std::vector<Pipe> pipes;
        int  score = 0;
        int  best = 0;
        bool started = false;                // 第一次拍翅膀才开始
        bool dead = false;

        void reset() {
            best = std::max(best, score);
            score = 0;
            birdY = H * 0.42f;
            birdVy = 0.0f;
            groundOffset = 0.0f;
            started = false;
            dead = false;
            pipes.clear();
            for (int i = 0; i < PIPE_COUNT; ++i) {
                Pipe p;
                p.x = W + 120.0f + i * PIPE_SPACING;
                p.gapY = newGapY();
                pipes.push_back(p);
            }
        }

        float newGapY() const {
            const float margin = PIPE_GAP * 0.5f + 60.0f;
            const float t = (float)(std::rand() % 1000) / 1000.0f;
            return margin + t * (GROUND_Y - margin * 2.0f);
        }

        void flap() {
            if (dead) { reset(); return; }
            started = true;
            birdVy = FLAP;
        }

        void update(float dt) {
            if (dead) return;

            // 还没开始时，鸟悬停着等玩家
            if (!started) {
                // 还没开始时，鸟停在起始高度等玩家
                return;
            }

            // ---- 1. 物理积分 ----
            birdVy += GRAVITY * dt;
            birdVy = std::min(birdVy, MAX_FALL);
            birdY += birdVy * dt;

            // ---- 2. 地面与天花板 ----
            if (birdY + BIRD_R >= GROUND_Y) { birdY = GROUND_Y - BIRD_R; dead = true; return; }
            if (birdY - BIRD_R < 0.0f) { birdY = BIRD_R; birdVy = 0.0f; }

            // ---- 3. 管道滚动 ----
            groundOffset += PIPE_SPEED * dt;
            for (Pipe& p : pipes) {
                p.x -= PIPE_SPEED * dt;

                // 跑出屏幕：挪到最右边，重新抽一个缝隙高度
                if (p.x + PIPE_W < -20.0f) {
                    float rightmost = -1e9f;
                    for (const Pipe& q : pipes) rightmost = std::max(rightmost, q.x);
                    p.x = rightmost + PIPE_SPACING;
                    p.gapY = newGapY();
                    p.passed = false;
                }

                // 计分：整根管道都到了鸟后面
                if (!p.passed && p.x + PIPE_W < BIRD_X - BIRD_R) {
                    p.passed = true;
                    ++score;
                }
            }

            // ---- 4. 碰撞 ----
            for (const Pipe& p : pipes) {
                if (hitsBird(p)) { dead = true; return; }
            }
        }

        // 圆（鸟）与两根矩形（上下管道）的碰撞
        bool hitsBird(const Pipe& p) const {
            if (BIRD_X + BIRD_R < p.x || BIRD_X - BIRD_R > p.x + PIPE_W) return false;

            const float top = p.gapY - PIPE_GAP * 0.5f;      // 上管道下边缘
            const float bottom = p.gapY + PIPE_GAP * 0.5f;   // 下管道上边缘

            // 圆心到矩形的最近点距离
            auto circleHitsRect = [&](float rx, float ry, float rw, float rh) {
                const float nx = std::clamp(BIRD_X, rx, rx + rw);
                const float ny = std::clamp(birdY, ry, ry + rh);
                const float dx = BIRD_X - nx, dy = birdY - ny;
                return dx * dx + dy * dy < BIRD_R * BIRD_R;
            };

            return circleHitsRect(p.x, -100.0f, PIPE_W, top + 100.0f)      // 上管道
                || circleHitsRect(p.x, bottom, PIPE_W, GROUND_Y - bottom); // 下管道
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---------------- 管道 ----------------
        for (const Pipe& p : g.pipes) {
            const float top = p.gapY - PIPE_GAP * 0.5f;
            const float bottom = p.gapY + PIPE_GAP * 0.5f;

            canvas.rect(p.x, 0.0f, PIPE_W, top, Style().fill(pal::raised));
            canvas.rect(p.x, bottom, PIPE_W, GROUND_Y - bottom, Style().fill(pal::raised));

            // 管口：各加一条稍亮的边，看起来有厚度
            canvas.rect(p.x - 4.0f, top - 22.0f, PIPE_W + 8.0f, 22.0f,
                Style().fill(0xFF3D3F55).radius(3));
            canvas.rect(p.x - 4.0f, bottom, PIPE_W + 8.0f, 22.0f,
                Style().fill(0xFF3D3F55).radius(3));
        }

        // ---------------- 地面 ----------------
        canvas.rect(0.0f, GROUND_Y, (float)W, (float)(H - GROUND_Y), Style().fill(pal::surface));
        canvas.line(0.0f, GROUND_Y, (float)W, GROUND_Y, Style().stroke(pal::line).width(2));
        // 滚动的斜纹，让"世界在动"看得出来
        const float step = 34.0f;
        const float off = std::fmod(g.groundOffset, step);
        for (float x = -step; x < W + step; x += step)
            canvas.line(x - off, GROUND_Y + 8.0f, x - off - 7.0f, (float)H - 6.0f,
                Style().stroke(pal::line).width(3));

        // ---------------- 鸟 ----------------
        const uint32_t birdColor = g.dead ? pal::target : pal::player;
        canvas.circle(BIRD_X, g.birdY, BIRD_R, Style().fill(birdColor));
        // 翅膀：朝下落时往下翻，看起来像在拍
        const float wing = std::clamp(g.birdVy / 420.0f, -1.0f, 1.0f) * 5.0f;
        canvas.circle(BIRD_X - 5.0f, g.birdY + wing, BIRD_R * 0.52f,
            Style().fill(g.dead ? pal::target : pal::playerLit));
        // 眼睛
        canvas.circle(BIRD_X + 5.0f, g.birdY - 4.0f, 3.0f, Style().fill(pal::surface));

        // ---------------- 分数 ----------------
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.textCentered(W / 2, 54, buf, 40, pal::text, FontStyle::Bold);

        std::snprintf(buf, sizeof(buf), "最高 %d", std::max(g.best, g.score));
        canvas.textCentered(W / 2, 88, buf, 12, pal::dim);

        // ---------------- 提示 / 结束 ----------------
        if (!g.started) {
            canvas.textCentered(W / 2, (int)(H * 0.66f), "按空格开始", 18, pal::text);
            canvas.textCentered(W / 2, (int)(H * 0.66f) + 30, "空格 / 点击 拍翅膀", 13, pal::dim);
        }
        else if (g.dead) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 30, "撞上了", 30, pal::target, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "得分 %d", g.score);
            canvas.textCentered(W / 2, H / 2 + 6, buf, 16, pal::text);
            canvas.textCentered(W / 2, H / 2 + 38, "按空格重开", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Flappy · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        if (in.keyPressed(0x20)) g.flap();       // 空格
        g.update(dt);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}
