// PA2D 示例：乒乓球
//
// 玩法：左边是你（W/S 或 ↑/↓），右边是电脑。先得 5 分者胜，空格重开。
//
// 这个示例想讲一件事：**球的反弹方向要归一化**。
// 每次被挡板打到就加速，但如果只是把速度乘以一个系数，角度也会跟着变，
// 几轮之后球会变成几乎垂直地上下弹，游戏就废了。正确做法是：
// 先算出方向（单位向量），再乘上"当前这一局允许的最大速度"。
//
// 结构和其他示例一致：常量 → 状态 → 规则 → 绘制 → 主循环。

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

    const float MARGIN = 24.0f;              // 上下边距
    const float PADDLE_W = 12.0f;
    const float PADDLE_H = 88.0f;
    const float BALL_R = 10.0f;

    const float PLAYER_SPEED = 520.0f;       // 玩家挡板速度（像素/秒）
    const float AI_SPEED = 380.0f;           // 电脑稍慢一点，才打得过
    const float BALL_SPEED_START = 360.0f;
    const float BALL_SPEED_STEP = 26.0f;     // 每接一次加多少
    const float BALL_SPEED_MAX = 760.0f;     // 上限，否则后面反应不过来
    const int   WIN_SCORE = 5;

    // ==================== 状态 ====================
    struct Game {
        float playerY = (H - PADDLE_H) * 0.5f;
        float aiY = (H - PADDLE_H) * 0.5f;

        float ballX = 0.0f, ballY = 0.0f;
        float velX = 0.0f, velY = 0.0f;      // 方向 × 速度
        float speed = BALL_SPEED_START;

        int  playerScore = 0;
        int  aiScore = 0;
        bool over = false;

        // 发球：dir = +1 往右飞（开给玩家接），-1 往左
        void serve(int dir) {
            ballX = W * 0.5f;
            ballY = H * 0.5f;
            speed = BALL_SPEED_START;

            // 随机一个 ±30° 的出发角度，避免每局都一样
            const float angle = ((std::rand() % 61) - 30) * 3.14159265f / 180.0f;
            velX = std::cos(angle) * speed * dir;
            velY = std::sin(angle) * speed;
        }

        void reset() {
            playerScore = aiScore = 0;
            over = false;
            playerY = aiY = (H - PADDLE_H) * 0.5f;
            serve(1);
        }

        // 圆（球）是否和挡板相撞
        bool hitsPaddle(float px, float py) const {
            return ballX + BALL_R > px && ballX - BALL_R < px + PADDLE_W &&
                   ballY + BALL_R > py && ballY - BALL_R < py + PADDLE_H;
        }

        // 把方向归一化后重新乘上当前速度
        void normalizeVelocity() {
            const float len = std::sqrt(velX * velX + velY * velY);
            if (len < 0.0001f) return;
            velX = velX / len * speed;
            velY = velY / len * speed;
        }

        void update(float dt, const Input& in) {
            // ---- 玩家 ----
            if (in.keyDown(0x57) || in.keyDown(0x26)) playerY -= PLAYER_SPEED * dt;   // W / ↑
            if (in.keyDown(0x53) || in.keyDown(0x28)) playerY += PLAYER_SPEED * dt;   // S / ↓
            playerY = std::clamp(playerY, MARGIN, H - MARGIN - PADDLE_H);

            if (over) return;

            // ---- 电脑：朝球的方向追，但速度有限 ----
            const float target = ballY - PADDLE_H * 0.5f;
            const float diff = target - aiY;
            const float step = std::min(AI_SPEED * dt, std::abs(diff));
            aiY += (diff > 0 ? step : -step);
            aiY = std::clamp(aiY, MARGIN, H - MARGIN - PADDLE_H);

            // ---- 球 ----
            ballX += velX * dt;
            ballY += velY * dt;

            // 上下墙
            if (ballY - BALL_R < MARGIN) { ballY = MARGIN + BALL_R; velY = -velY; }
            if (ballY + BALL_R > H - MARGIN) { ballY = H - MARGIN - BALL_R; velY = -velY; }

            // 挡板：把球推出来，反转 x 方向，并提速
            if (velX < 0 && hitsPaddle(MARGIN, playerY)) {
                ballX = MARGIN + PADDLE_W + BALL_R;
                velX = -velX;
                speed = std::min(BALL_SPEED_MAX, speed + BALL_SPEED_STEP);
            }
            if (velX > 0 && hitsPaddle(W - MARGIN - PADDLE_W, aiY)) {
                ballX = W - MARGIN - PADDLE_W - BALL_R;
                velX = -velX;
                speed = std::min(BALL_SPEED_MAX, speed + BALL_SPEED_STEP);
            }

            normalizeVelocity();          // ← 关键：只改速度大小，不改方向

            // ---- 得分 ----
            if (ballX < -BALL_R) {
                if (++aiScore >= WIN_SCORE) over = true; else serve(1);
            }
            if (ballX > W + BALL_R) {
                if (++playerScore >= WIN_SCORE) over = true; else serve(-1);
            }
        }
    };

    // ==================== 绘制 ====================
    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // 中线：虚线，把场地一分为二
        for (int y = (int)MARGIN; y < H - (int)MARGIN; y += 32)
            canvas.rect((float)W * 0.5f - 1.0f, (float)y, 2.0f, 16.0f,
                Style().fill(pal::line));

        // 上下边界
        canvas.line(MARGIN, MARGIN, (float)W - MARGIN, MARGIN,
            Style().stroke(pal::line).width(2));
        canvas.line(MARGIN, (float)H - MARGIN, (float)W - MARGIN, (float)H - MARGIN,
            Style().stroke(pal::line).width(2));

        // 两块挡板：玩家绿、电脑粉
        canvas.rect(MARGIN, g.playerY, PADDLE_W, PADDLE_H,
            Style().fill(pal::player).radius(6));
        canvas.rect((float)W - MARGIN - PADDLE_W, g.aiY, PADDLE_W, PADDLE_H,
            Style().fill(pal::target).radius(6));

        // 球
        canvas.circle(g.ballX, g.ballY, BALL_R, Style().fill(pal::reward));

        // ---- 比分 ----
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", g.playerScore);
        canvas.textCentered(W / 2 - 80, 62, buf, 52, pal::player, FontStyle::Bold);

        std::snprintf(buf, sizeof(buf), "%d", g.aiScore);
        canvas.textCentered(W / 2 + 80, 62, buf, 52, pal::target, FontStyle::Bold);

        // ---- 结束 ----
        if (g.over) {
            const bool win = g.playerScore > g.aiScore;
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 74, 340, 148,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));

            canvas.textCentered(W / 2, H / 2 - 30, win ? "你赢了" : "电脑赢了", 32,
                win ? pal::player : pal::target, FontStyle::Bold);
            canvas.textCentered(W / 2, H / 2 + 42, "按空格重开", 15, pal::dim);
        }
        else {
            canvas.textCentered(W / 2, H - 44, "W / S 或 ↑ / ↓ 移动挡板", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Pong · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (g.over && in.keyPressed(0x20)) g.reset();     // 空格重开
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}