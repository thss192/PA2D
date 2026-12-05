// Prism Breaker — 一个用 PA2D 写的打砖块小游戏。
// 键盘：← → 或 A / D 移动挡板，空格发球 / 重开。
#include <pa2d.h>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

using namespace pa2d;

namespace {
const int W = 800;
const int H = 600;
const int COLS = 8;
const int ROWS = 4;
const float BW = 84.0f;    // brick width
const float BH = 26.0f;    // brick height
const float GAP = 6.0f;
const float LEFT = 28.0f;
const float TOP = 104.0f;
const float PW = 120.0f;   // paddle width
const float PH = 16.0f;
const float PY = 532.0f;
const float BR = 9.0f;     // ball radius
const unsigned int ROWC[ROWS] = {0xFF6EE7F9u, 0xFFA78BFAu, 0xFFFBBF24u, 0xFFFF6B6Bu};
}  // namespace

struct Brick {
    float x, y;
    bool alive;
    unsigned int color;
};

static Style glow(unsigned int color, float radius) {
    return Style().fill(color).radius(radius);
}

int main() {
    Window win(W, H, "Prism Breaker");
    Canvas canvas(W, H, 0xFF0B0C10);
    win.show();

    std::vector<Brick> bricks;
    float paddle = (W - PW) / 2;
    float bx = W / 2, by = PY - 40;
    float vx = 0, vy = 0;
    int score = 0, lives = 3, frame = 0;
    bool launched = false, over = false, cleared = false, spaceWas = false;
    float trailX[12] = {0}, trailY[12] = {0};
    int trailN = 0;

    auto buildBricks = [&]() {
        bricks.clear();
        for (int r = 0; r < ROWS; ++r) {
            for (int c = 0; c < COLS; ++c) {
                bricks.push_back(Brick{LEFT + c * (BW + GAP), TOP + r * (BH + GAP), true, ROWC[r]});
            }
        }
    };
    auto resetBall = [&]() {
        bx = paddle + PW / 2;
        by = PY - 40;
        vx = vy = 0;
        launched = false;
        trailN = 0;
    };
    buildBricks();

    // 原生 render() 不做垂直同步，release 下一帧可能只有零点几毫秒，
    // 所以移动量必须按时间算，不能按帧算。k 以 60fps 为基准，保持原手感。
    auto last = std::chrono::steady_clock::now();

    while (!win.isClosed()) {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (dt > 0.05f) dt = 0.05f;   // 卡顿/切后台后不要一次穿过砖块
        float k = dt * 60.0f;
        ++frame;

        // ---------------- input ----------------
        float speed = 8.5f * k;
        if (win.isKeyPressed(37) || win.isKeyPressed(65)) paddle -= speed;
        if (win.isKeyPressed(39) || win.isKeyPressed(68)) paddle += speed;
        if (paddle < 18) paddle = 18;
        if (paddle > W - 18 - PW) paddle = W - 18 - PW;

        bool space = win.isKeyPressed(32);
        if (space && !spaceWas) {
            if (over || cleared) {
                score = 0; lives = 3; over = cleared = false;
                buildBricks();
                paddle = (W - PW) / 2;
                resetBall();
            } else if (!launched) {
                launched = true;
                vx = 4.2f;
                vy = -5.8f;
            }
        }
        spaceWas = space;

        // ---------------- physics ----------------
        if (launched && !over && !cleared) {
            bx += vx * k;
            by += vy * k;

            if (bx < 18 + BR) { bx = 18 + BR; vx = std::fabs(vx); }
            if (bx > W - 18 - BR) { bx = W - 18 - BR; vx = -std::fabs(vx); }
            if (by < 70 + BR) { by = 70 + BR; vy = std::fabs(vy); }

            if (vy > 0 && by + BR >= PY && by - BR <= PY + PH + 4 &&
                bx >= paddle - BR && bx <= paddle + PW + BR) {
                by = PY - BR;
                float rel = (bx - (paddle + PW / 2)) / (PW / 2);
                if (rel > 1) rel = 1;
                if (rel < -1) rel = -1;
                vx = rel * 6.2f;
                vy = -std::fabs(vy);
                if (std::fabs(vx) < 1.4f) vx = vx < 0 ? -1.4f : 1.4f;
            }

            for (auto& b : bricks) {
                if (!b.alive) continue;
                if (bx + BR > b.x && bx - BR < b.x + BW &&
                    by + BR > b.y && by - BR < b.y + BH) {
                    b.alive = false;
                    score += 10;
                    vy = -vy;
                    break;
                }
            }

            for (int i = 11; i > 0; --i) { trailX[i] = trailX[i - 1]; trailY[i] = trailY[i - 1]; }
            trailX[0] = bx;
            trailY[0] = by;
            if (trailN < 12) ++trailN;

            int alive = 0;
            for (auto& b : bricks) if (b.alive) ++alive;
            if (alive == 0) { cleared = true; launched = false; }

            if (by - BR > H) {
                --lives;
                if (lives <= 0) { lives = 0; over = true; launched = false; }
                else resetBall();
            }
        } else if (!launched && !over && !cleared) {
            bx = paddle + PW / 2;
            by = PY - 40;
        }

        // ---------------- draw ----------------
        canvas.clear(0xFF0B0C10);

        for (int x = 20; x < W; x += 40) canvas.line(x, 72, x, H - 16, Style().stroke(0x08FFFFFF));
        for (int y = 80; y < H; y += 40) canvas.line(20, y, W - 20, y, Style().stroke(0x08FFFFFF));

        for (auto& b : bricks) {
            if (!b.alive) continue;
            canvas.rect(b.x, b.y, BW, BH, Style().fill(b.color).radius(6));
            canvas.rect(b.x + 4, b.y + 3, BW - 8, 3, Style().fill(0x55FFFFFF).radius(2));
        }

        for (int i = 0; i < trailN; ++i) {
            int a = 46 - i * 3;
            if (a < 6) a = 6;
            float r = BR * (1.0f - i * 0.055f);
            canvas.circle(trailX[i], trailY[i], r, Style().fill((static_cast<unsigned int>(a) << 24) | 0x6EE7F9));
        }

        float pulse = 0.5f + 0.5f * std::sin(frame * 0.08f);
        canvas.rect(paddle - 6, PY - 5, PW + 12, PH + 10,
                    Style().fill(0x1E6EE7F9).radius(12));
        canvas.rect(paddle, PY, PW, PH, Style().fill(0xFF6EE7F9).radius(8));
        canvas.rect(paddle + 10, PY + 4, PW - 20, 3,
                    Style().fill(0xCCFFFFFF).radius(2));

        if (!over) {
            canvas.circle(bx, by, BR * (2.4f + pulse * 0.3f), Style().fill(0x2A6EE7F9));
            canvas.circle(bx, by, BR, Style().fill(0xFFF8FAFC));
            canvas.circle(bx - 2, by - 2, BR * 0.45f, Style().fill(0xFFFFFFFF));
        }

        // HUD
        canvas.rect(0, 0, W, 64, Style().fill(0xF20B0C10));
        canvas.line(0, 64, W, 64, Style().stroke(0xFF1E232B));
        canvas.text(24, 16, "PRISM BREAKER", 12, 0xFF6B7280);
        canvas.text(24, 32, std::to_string(score), 24, 0xFFE5E7EB, FontStyle::Bold);
        canvas.text(W - 150, 20, "LIVES", 12, 0xFF6B7280);
        for (int i = 0; i < 3; ++i) {
            unsigned int c = i < lives ? 0xFFFF6B6B : 0x33FFFFFF;
            canvas.circle(static_cast<float>(W - 118 + i * 26), 40, 7, Style().fill(c));
        }

        if (over) {
            canvas.rect(228, 246, 344, 116, Style().fill(0xE60B0C10).radius(16).stroke(0xFF2A3038));
            canvas.textCentered(400, 278, "GAME OVER", 30, 0xFFFF6B6B, FontStyle::Bold);
            canvas.textCentered(400, 318, "得分 " + std::to_string(score) + " · 按空格重开", 15, 0xFF9CA3AF);
        } else if (cleared) {
            canvas.rect(228, 246, 344, 116, Style().fill(0xE60B0C10).radius(16).stroke(0xFF2A3038));
            canvas.textCentered(400, 278, "CLEAR!", 30, 0xFF6EE7F9, FontStyle::Bold);
            canvas.textCentered(400, 318, "得分 " + std::to_string(score) + " · 按空格再来一局", 15, 0xFF9CA3AF);
        } else if (!launched) {
            canvas.rect(250, 258, 300, 84, Style().fill(0xCC0B0C10).radius(14).stroke(0xFF2A3038));
            canvas.textCentered(400, 284, "按空格发球", 24, 0xFFE5E7EB, FontStyle::Bold);
            canvas.textCentered(400, 316, "← → 移动挡板", 14, 0xFF9CA3AF);
        }

        win.render(canvas);
    }
    return 0;
}