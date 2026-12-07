// PA2D 示例：Pong —— 用 Loop 写的极简经典游戏
//
// 左边是你（W/S 或 ↑/↓），右边是电脑。先得 5 分者胜，结束后按空格重开。
// 这份代码在桌面和 Web 端都能跑，因为 Loop 是两端通用的。

#include <pa2d.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

using namespace pa2d;

namespace {
    const int   W = 800, H = 600;
    const float PADDLE_W = 12.0f, PADDLE_H = 88.0f;
    const float BALL_R = 10.0f;
    const float MARGIN = 24.0f;          // 场地边距
    const float PLAYER_SPEED = 520.0f;   // 玩家挡板速度（像素/秒）
    const float AI_SPEED = 360.0f;       // 电脑跟球速度，故意比玩家慢
    const float BALL_SPEED_0 = 360.0f;
    const float BALL_STEP = 22.0f;       // 每接一次球加速一点
    const int   WIN_SCORE = 5;

    // 左右挡板与球
    struct State {
        float px = MARGIN, py = (H - PADDLE_H) / 2;
        float ax = W - MARGIN - PADDLE_W, ay = (H - PADDLE_H) / 2;
        float bx = W / 2.0f, by = H / 2.0f;
        float vx = 0, vy = 0, speed = BALL_SPEED_0;
        int   left = 0, right = 0;
        bool  over = false;

        void serve(int dir) {            // dir: -1 向左发球，1 向右
            bx = W / 2.0f; by = H / 2.0f;
            speed = BALL_SPEED_0;
            const float a = (float)((rand() % 60) - 30) * 3.14159265f / 180.0f;   // ±30°
            vx = std::cos(a) * speed * dir;
            vy = std::sin(a) * speed;
        }

        bool hits(float x, float y) const {
            return bx + BALL_R > x && bx - BALL_R < x + PADDLE_W &&
                   by + BALL_R > y && by - BALL_R < y + PADDLE_H;
        }
    };
}

int main() {
    Loop loop(W, H, "Pong · PA2D");
    Canvas canvas(W, H);

    State s;
    s.serve(1);

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        // ---------- 输入：移动左挡板 ----------
        if (in.keyDown(0x57) || in.keyDown(0x26)) s.py -= PLAYER_SPEED * dt;   // W / ↑
        if (in.keyDown(0x53) || in.keyDown(0x28)) s.py += PLAYER_SPEED * dt;   // S / ↓
        s.py = std::clamp(s.py, MARGIN, H - MARGIN - PADDLE_H);

        if (!s.over) {
            // ---------- 电脑：追着球走，但追不满 ----------
            const float target = s.by - PADDLE_H / 2.0f;
            const float d = target - s.ay;
            const float step = std::min(AI_SPEED * dt, std::fabs(d));
            s.ay += (d > 0 ? step : -step);
            s.ay = std::clamp(s.ay, MARGIN, H - MARGIN - PADDLE_H);

            // ---------- 球 ----------
            s.bx += s.vx * dt;
            s.by += s.vy * dt;

            if (s.by < MARGIN + BALL_R) { s.by = MARGIN + BALL_R; s.vy = -s.vy; }
            if (s.by > H - MARGIN - BALL_R) { s.by = H - MARGIN - BALL_R; s.vy = -s.vy; }

            if (s.vx < 0 && s.hits(s.px, s.py)) {
                s.bx = s.px + PADDLE_W + BALL_R;
                s.vx = -s.vx;
                s.speed += BALL_STEP;
            }
            if (s.vx > 0 && s.hits(s.ax, s.ay)) {
                s.bx = s.ax - BALL_R;
                s.vx = -s.vx;
                s.speed += BALL_STEP;
            }

            // 每次反弹后归一到当前速度（这样只会变快，不会因为角度变慢）
            const float len = std::sqrt(s.vx * s.vx + s.vy * s.vy);
            if (len > 0.0f) { s.vx = s.vx / len * s.speed; s.vy = s.vy / len * s.speed; }

            // ---------- 得分 ----------
            if (s.bx < 0) {
                if (++s.right >= WIN_SCORE) s.over = true; else s.serve(1);
            }
            if (s.bx > W) {
                if (++s.left >= WIN_SCORE) s.over = true; else s.serve(-1);
            }
        }
        else if (in.keyPressed(0x20)) {   // 空格重开
            s.left = s.right = 0;
            s.over = false;
            s.serve(1);
        }

        // ---------- 绘制 ----------
        canvas.clear(0xFF0B0C10);

        // 中线（虚线）
        for (int y = MARGIN; y < H - MARGIN; y += 32)
            canvas.rect(W / 2.0f - 2, (float)y, 4, 16, 0x22FFFFFF_fill);

        // 上下边界
        canvas.rect(MARGIN, MARGIN - 4, W - MARGIN * 2, 4, 0x33FFFFFF_fill);
        canvas.rect(MARGIN, H - MARGIN, W - MARGIN * 2, 4, 0x33FFFFFF_fill);

        // 挡板
        canvas.rect(s.px, s.py, PADDLE_W, PADDLE_H, 0xFF6EE7F9_fill + 8_r);
        canvas.rect(s.ax, s.ay, PADDLE_W, PADDLE_H, 0xFFFBBF24_fill + 8_r);

        // 球
        canvas.circle(s.bx, s.by, BALL_R, 0xFFF3F4F6_fill);

        // 比分
        canvas.textCentered(W / 2.0f - 80, 56, std::to_string(s.left), 56, 0xFF6EE7F9, FontStyle::Bold);
        canvas.textCentered(W / 2.0f + 80, 56, std::to_string(s.right), 56, 0xFFFBBF24, FontStyle::Bold);
        canvas.textCentered(W / 2.0f, 40, "VS", 16, 0xFF4B5563);

        // 提示 / 结束
        if (s.over) {
            const bool win = s.left > s.right;
            canvas.rect(W / 2.0f - 170, H / 2.0f - 70, 340, 140, Style().fill(0xE60B0C10).radius(16).stroke(0xFF2A3038));
            canvas.textCentered(W / 2.0f, H / 2.0f - 24, win ? "你赢了！" : "电脑赢了", 34,
                                win ? 0xFF6EE7F9 : 0xFFFBBF24, FontStyle::Bold);
            canvas.textCentered(W / 2.0f, H / 2.0f + 28, "按空格重开", 18, 0xFF9CA3AF);
        }
        else {
            canvas.textCentered(W / 2.0f, H - 64, "W / S 或 ↑ / ↓ 移动挡板", 15, 0xFF4B5563);
        }

        loop.present(canvas);
    }
    return 0;
}