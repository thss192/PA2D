// PA2D 示例：打砖块
//
// 玩法：← → 或 A/D 移动挡板，把球弹回去打掉所有砖块。掉球扣一条命，三条用完结束。
//
// 这个示例想讲一件事：**反弹角度不该只是"把速度反过来"**。
//
//     如果球撞到挡板就单纯 velY = -velY，那球的轨迹永远是老几样，玩起来很闷，
//     而且很难主动控制方向。经典做法是：看球打在挡板的哪个位置 ——
//     正中就几乎竖直弹回，越靠两端反弹角越斜。这样玩家能"瞄准"，
//     手感立刻就不一样了。
//
// 另一个小点是关卡数值：砖块、命、速度都放在常量里，调难度只动这几个数。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;

    const int BRICK_COLS = 10;
    const int BRICK_ROWS = 6;
    const int BRICK_W = 70;
    const int BRICK_H = 24;
    const int BRICK_GAP = 4;
    const int BRICK_X = (W - (BRICK_COLS * (BRICK_W + BRICK_GAP) - BRICK_GAP)) / 2;
    const int BRICK_Y = 80;

    const float PADDLE_W = 110.0f;
    const float PADDLE_H = 14.0f;
    const float PADDLE_Y = 546.0f;
    const float PADDLE_SPEED = 620.0f;

    const float BALL_R = 8.0f;
    const float BALL_SPEED_START = 380.0f;
    const float BALL_SPEED_STEP = 22.0f;     // 每打掉一块快一点
    const float BALL_SPEED_MAX = 720.0f;

    const int LIVES = 3;

    // ==================== 状态 ====================
    struct Game {
        bool brick[BRICK_ROWS][BRICK_COLS] = {};
        int  paddleX = 0;
        float ballX = 0, ballY = 0;
        float velX = 0, velY = 0;
        float speed = BALL_SPEED_START;
        int  score = 0;
        int  lives = LIVES;
        bool waiting = true;                 // 等玩家按键发球
        bool dead = false;

        void resetBricks() {
            for (int y = 0; y < BRICK_ROWS; ++y)
                for (int x = 0; x < BRICK_COLS; ++x)
                    brick[y][x] = true;
        }

        void reset() {
            resetBricks();
            paddleX = (W - (int)PADDLE_W) / 2;
            score = 0;
            lives = LIVES;
            speed = BALL_SPEED_START;
            dead = false;
            parkBall();
        }

        // 把球放回挡板上，等玩家发球
        void parkBall() {
            ballX = paddleX + PADDLE_W * 0.5f;
            ballY = PADDLE_Y - BALL_R - 2.0f;
            velX = 0;
            velY = 0;
            waiting = true;
        }

        void launch() {
            if (!waiting) return;
            waiting = false;
            // 出发角度随机在 ±25° 之间，免得每局开头都一样
            const float angle = ((std::rand() % 51) - 25) * 3.14159265f / 180.0f;
            velX = std::sin(angle) * speed;
            velY = -std::cos(angle) * speed;
        }

        int bricksLeft() const {
            int n = 0;
            for (int y = 0; y < BRICK_ROWS; ++y)
                for (int x = 0; x < BRICK_COLS; ++x)
                    if (brick[y][x]) ++n;
            return n;
        }

        // 把方向归一化后乘上当前速度（和 pong 里同一个手法）
        void normalize() {
            const float len = std::sqrt(velX * velX + velY * velY);
            if (len < 0.0001f) return;
            velX = velX / len * speed;
            velY = velY / len * speed;
        }

        void update(float dt, const Input& in) {
            if (dead) return;

            // ---- 挡板 ----
            if (in.keyDown(0x25) || in.keyDown(0x41)) paddleX -= (int)(PADDLE_SPEED * dt);   // ← / A
            if (in.keyDown(0x27) || in.keyDown(0x44)) paddleX += (int)(PADDLE_SPEED * dt);   // → / D
            paddleX = std::clamp(paddleX, 0, W - (int)PADDLE_W);

            if (waiting) {
                // 待发球时，球跟着挡板走
                ballX = paddleX + PADDLE_W * 0.5f;
                ballY = PADDLE_Y - BALL_R - 2.0f;
                if (in.keyPressed(0x20)) launch();       // 空格发球
                return;
            }

            // ---- 移动 ----
            ballX += velX * dt;
            ballY += velY * dt;

            // ---- 左右墙 ----
            if (ballX - BALL_R < 0.0f) { ballX = BALL_R; velX = -velX; }
            if (ballX + BALL_R > (float)W) { ballX = (float)W - BALL_R; velX = -velX; }
            // ---- 上墙 ----
            if (ballY - BALL_R < 0.0f) { ballY = BALL_R; velY = -velY; }

            // ---- 挡板 ----
            if (velY > 0 &&
                ballY + BALL_R > PADDLE_Y && ballY - BALL_R < PADDLE_Y + PADDLE_H &&
                ballX + BALL_R > paddleX && ballX - BALL_R < paddleX + PADDLE_W) {

                ballY = PADDLE_Y - BALL_R;

                // 关键：看球打在挡板的哪个位置，决定反弹角度
                //   相对位置 -1 = 最左，0 = 正中，+1 = 最右
                const float rel = (ballX - (paddleX + PADDLE_W * 0.5f)) / (PADDLE_W * 0.5f);
                const float angle = std::clamp(rel, -1.0f, 1.0f) * 1.05f;   // 最大约 60°
                velX = std::sin(angle) * speed;
                velY = -std::cos(angle) * speed;
            }

            // ---- 砖块 ----
            // 找到球覆盖的第一个砖块格子，打掉它并把球弹出来
            for (int y = 0; y < BRICK_ROWS; ++y) {
                for (int x = 0; x < BRICK_COLS; ++x) {
                    if (!brick[y][x]) continue;

                    const float bx = (float)(BRICK_X + x * (BRICK_W + BRICK_GAP));
                    const float by = (float)(BRICK_Y + y * (BRICK_H + BRICK_GAP));

                    if (ballX + BALL_R < bx || ballX - BALL_R > bx + BRICK_W ||
                        ballY + BALL_R < by || ballY - BALL_R > by + BRICK_H) continue;

                    brick[y][x] = false;
                    score += 10;
                    speed = std::min(BALL_SPEED_MAX, speed + BALL_SPEED_STEP);

                    // 判断从哪一侧撞进来：竖直方向重叠得更少，就是上下撞
                    const float overlapX = std::min(ballX + BALL_R, bx + BRICK_W) - std::max(ballX - BALL_R, bx);
                    const float overlapY = std::min(ballY + BALL_R, by + BRICK_H) - std::max(ballY - BALL_R, by);
                    if (overlapX < overlapY) velX = -velX;
                    else                     velY = -velY;

                    normalize();
                    return;                     // 一拍只处理一块
                }
            }

            // ---- 掉球 ----
            if (ballY - BALL_R > (float)H) {
                if (--lives <= 0) dead = true;
                else { speed = BALL_SPEED_START; parkBall(); }
            }

            // ---- 清空 ----
            if (bricksLeft() == 0) {
                speed = BALL_SPEED_START;
                resetBricks();
                score += 100;
                parkBall();
            }
        }
    };

    // 每行一个颜色，越靠上越"贵"
    uint32_t brickColor(int row) {
        switch (row) {
        case 0: return pal::target;
        case 1: return pal::extra;
        case 2: return pal::info;
        case 3: return pal::reward;
        case 4: return pal::player;
        default: return 0xFF94E2D5;
        }
    }

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---- 砖块 ----
        for (int y = 0; y < BRICK_ROWS; ++y) {
            for (int x = 0; x < BRICK_COLS; ++x) {
                if (!g.brick[y][x]) continue;
                canvas.rect((float)(BRICK_X + x * (BRICK_W + BRICK_GAP)),
                    (float)(BRICK_Y + y * (BRICK_H + BRICK_GAP)),
                    (float)BRICK_W, (float)BRICK_H,
                    Style().fill(brickColor(y)).radius(5));
            }
        }

        // ---- 挡板与球 ----
        canvas.rect((float)g.paddleX, PADDLE_Y, PADDLE_W, PADDLE_H,
            Style().fill(pal::player).radius(6));
        canvas.circle(g.ballX, g.ballY, BALL_R, Style().fill(pal::reward));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "打砖块", 19, pal::text, FontStyle::Bold);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "剩余 %d 块", g.bricksLeft());
        canvas.text(20, 38, buf, 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.textCentered(640, 26, buf, 20, pal::reward, FontStyle::Bold);
        canvas.textCentered(640, 46, "分数", 11, pal::dim);

        // 命用小球点数表示，比写数字直观
        for (int i = 0; i < g.lives; ++i)
            canvas.circle((float)(720 + i * 22), 32.0f, 6.0f, Style().fill(pal::player));

        // ---- 提示 / 结束 ----
        if (g.dead) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 24, "没命了", 30, pal::target, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "%d 分", g.score);
            canvas.textCentered(W / 2, H / 2 + 12, buf, 16, pal::text);
            canvas.textCentered(W / 2, H / 2 + 44, "按 R 重开", 13, pal::dim);
        }
        else if (g.waiting) {
            canvas.textCentered(W / 2, PADDLE_Y - 46, "按空格发球", 15, pal::text);
            canvas.textCentered(W / 2, PADDLE_Y - 24, "← → 或 A / D 移动挡板", 12, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Breakout · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(99);
    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (g.dead && in.keyPressed(0x52)) g.reset();     // R
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}
