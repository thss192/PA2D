// PA2D 示例：俄罗斯方块
//
// 玩法：← → 移动，↑ 旋转，↓ 加速下落，空格直接落底。填满一行就消掉。
//
// 这个示例想讲一件事：**用一个 4x4 方阵表示方块**。
//
//     每个方块都放在 4x4 的格子里，空的地方记为 0，有方块的地方记颜色编号。
//     这样"旋转"就变成了对 4x4 方阵做一次转置 —— 不用为每个方块写旋转表，
//     也不用担心七种方块各写一套代码。
//
//     方阵统一大小还有个好处：碰撞检测只需要遍历这 16 个格子，
//     和方块长什么样无关。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int COLS = 10;                     // 棋盘宽（格）
    const int ROWS = 20;                     // 棋盘高（格）
    const int CELL = 26;                     // 格子边长
    const int BOARD_W = COLS * CELL;         // 260
    const int BOARD_H = ROWS * CELL;         // 520
    const int BOARD_X = (W - BOARD_W) / 2;   // 270
    const int BOARD_Y = (H - BOARD_H) / 2;   // 40

    const float FALL_START = 0.62f;          // 每下落一格的间隔（秒）
    const float FALL_MIN = 0.09f;
    const float FALL_STEP = 0.03f;           // 每消一行加快多少

    // 七种方块，每种是一个 4x4 方阵。数字代表颜色编号（0 = 空）
    // 用字符画出来更直观：
    //     I:  1 1 1 1       J:  2 . . .      L:  . . 3 .
    //                             2 . . .         . . 3 .
    //                             2 2 . .         3 3 3 .
    //                             数字对应下面的 TETRO 颜色表
    const int SHAPES[7][4][4] = {
        // I
        { {0,0,0,0}, {1,1,1,1}, {0,0,0,0}, {0,0,0,0} },
        // J
        { {2,0,0,0}, {2,0,0,0}, {2,2,0,0}, {0,0,0,0} },
        // L
        { {0,0,3,0}, {0,0,3,0}, {3,3,3,0}, {0,0,0,0} },
        // O
        { {0,4,4,0}, {0,4,4,0}, {0,0,0,0}, {0,0,0,0} },
        // S
        { {0,5,5,0}, {5,5,0,0}, {0,0,0,0}, {0,0,0,0} },
        // T
        { {0,6,0,0}, {6,6,6,0}, {0,0,0,0}, {0,0,0,0} },
        // Z
        { {7,7,0,0}, {0,7,7,0}, {0,0,0,0}, {0,0,0,0} },
    };

    // 每种编号对应的颜色
    const uint32_t TETRO_COLOR[8] = {
        0,              // 0 不用
        pal::info,      // 1 I —— 蓝
        pal::extra,     // 2 J —— 紫
        pal::reward,    // 3 L —— 黄
        pal::player,    // 4 O —— 绿
        pal::target,    // 5 S —— 粉
        0xFF94E2D5,     // 6 T —— 青
        0xFF89DCEB,     // 7 Z —— 浅蓝
    };

    // ==================== 状态 ====================
    struct Piece {
        int shape[4][4];                     // 4x4 方阵
        int x = 3, y = 0;                    // 左上角在棋盘上的位置
    };

    struct Game {
        int  board[ROWS][COLS] = {};         // 0 = 空，否则是颜色编号
        Piece cur;                           // 当前方块
        Piece next;                          // 下一个（显示在右边）
        int  score = 0;
        int  lines = 0;
        float fall = FALL_START;             // 当前下落间隔
        float wait = 0.0f;                   // 距离下一格还差多少秒
        bool dead = false;

        bool fits(int sx, int sy, const int shape[4][4]) const {
            for (int y = 0; y < 4; ++y) {
                for (int x = 0; x < 4; ++x) {
                    if (!shape[y][x]) continue;
                    const int bx = sx + x, by = sy + y;
                    if (bx < 0 || bx >= COLS || by >= ROWS) return false;   // 出界
                    if (by >= 0 && board[by][bx]) return false;             // 撞到已有方块
                }
            }
            return true;
        }

        void spawn() {
            cur = next;
            cur.x = 3;
            cur.y = 0;
            makeNext();

            if (!fits(cur.x, cur.y, cur.shape)) dead = true;
        }

        void makeNext() {
            const int id = std::rand() % 7;
            std::memcpy(next.shape, SHAPES[id], sizeof(next.shape));
            next.x = 3;
            next.y = 0;
        }

        void reset() {
            std::memset(board, 0, sizeof(board));
            score = 0;
            lines = 0;
            fall = FALL_START;
            wait = 0.0f;
            dead = false;
            makeNext();
            spawn();
        }

        bool move(int dx, int dy) {
            if (fits(cur.x + dx, cur.y + dy, cur.shape)) {
                cur.x += dx;
                cur.y += dy;
                return true;
            }
            return false;
        }

        // 旋转 = 把 4x4 方阵转置。转完如果撞墙就试着左右挪一下，这叫"踢墙"。
        void rotate() {
            int rotated[4][4];
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    rotated[x][3 - y] = cur.shape[y][x];

            for (int kick = 0; kick <= 1; ++kick) {
                const int tryX = cur.x + (kick == 0 ? 0 : (cur.x < 3 ? 1 : -1));
                if (fits(tryX, cur.y, rotated)) {
                    std::memcpy(cur.shape, rotated, sizeof(rotated));
                    cur.x = tryX;
                    return;
                }
            }
        }

        // 把当前方块固定到棋盘，然后检查消行
        void lock() {
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x) {
                    if (!cur.shape[y][x]) continue;
                    const int by = cur.y + y, bx = cur.x + x;
                    if (by >= 0 && by < ROWS && bx >= 0 && bx < COLS)
                        board[by][bx] = cur.shape[y][x];
                }

            int cleared = 0;
            for (int y = ROWS - 1; y >= 0; --y) {
                bool full = true;
                for (int x = 0; x < COLS; ++x) if (!board[y][x]) { full = false; break; }
                if (!full) continue;

                // 这一行满了：把上面所有行整体下移一行
                for (int yy = y; yy > 0; --yy)
                    std::memcpy(board[yy], board[yy - 1], sizeof(board[yy]));
                std::memset(board[0], 0, sizeof(board[0]));
                ++cleared;
                ++y;                          // 同一行要再检查一次（上面那行挪下来了）
            }

            if (cleared > 0) {
                score += cleared * cleared * 100;   // 一次消得越多分越高
                lines += cleared;
                fall = std::max(FALL_MIN, fall - FALL_STEP * cleared);
            }

            spawn();
        }

        void update(float dt, const Input& in) {
            if (dead) return;

            const bool softDrop = in.keyDown(0x28);           // ↓ 加速
            const float interval = softDrop ? 0.05f : fall;

            wait += dt;
            while (wait >= interval) {
                wait -= interval;
                if (!move(0, 1)) {                            // 落不下去了
                    lock();
                    if (dead) return;
                }
            }
        }
    };

    // ==================== 绘制 ====================
    void drawCell(Canvas& canvas, int bx, int by, int colorId) {
        const float px = (float)(BOARD_X + bx * CELL);
        const float py = (float)(BOARD_Y + by * CELL);
        canvas.rect(px + 1.0f, py + 1.0f, CELL - 2.0f, CELL - 2.0f,
            Style().fill(TETRO_COLOR[colorId]).radius(4));
    }

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // 棋盘底
        canvas.rect((float)BOARD_X - 6, (float)BOARD_Y - 6,
            (float)BOARD_W + 12, (float)BOARD_H + 12,
            Style().fill(pal::surface).radius(8));

        // 已固定的方块
        for (int y = 0; y < ROWS; ++y)
            for (int x = 0; x < COLS; ++x)
                if (g.board[y][x]) drawCell(canvas, x, y, g.board[y][x]);

        // 正在下落的那一块
        if (!g.dead) {
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    if (g.cur.shape[y][x]) drawCell(canvas, g.cur.x + x, g.cur.y + y, g.cur.shape[y][x]);
        }

        // ---- 右侧信息面板 ----
        const int panelX = BOARD_X + BOARD_W + 40;
        canvas.text(panelX, 60, "下一个", 13, pal::dim);

        const float previewX = (float)panelX;
        const float previewY = 86.0f;
        canvas.rect(previewX, previewY, 4.0f * CELL, 4.0f * CELL,
            Style().fill(pal::surface).radius(8));
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                if (g.next.shape[y][x])
                    canvas.rect(previewX + x * CELL + 1.0f, previewY + y * CELL + 1.0f,
                        CELL - 2.0f, CELL - 2.0f,
                        Style().fill(TETRO_COLOR[g.next.shape[y][x]]).radius(4));

        canvas.text(panelX, previewY + 4.0f * CELL + 28, "分数", 13, pal::dim);
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.text(panelX, previewY + 4.0f * CELL + 48, buf, 26, pal::reward, FontStyle::Bold);

        canvas.text(panelX, previewY + 4.0f * CELL + 92, "消行", 13, pal::dim);
        std::snprintf(buf, sizeof(buf), "%d", g.lines);
        canvas.text(panelX, previewY + 4.0f * CELL + 112, buf, 26, pal::text, FontStyle::Bold);

        // ---- 操作提示 ----
        canvas.textCentered(W / 2, (float)H - 26,
            "← → 移动    ↑ 旋转    ↓ 加速    空格 落底", 13, pal::dim);

        // ---- 结束 ----
        if (g.dead) {
            canvas.rect((float)BOARD_X, (float)(BOARD_Y + BOARD_H / 2 - 70),
                (float)BOARD_W, 140,
                Style().fill(0xE6181825).radius(12).stroke(pal::line).width(2));
            canvas.textCentered(BOARD_X + BOARD_W / 2, BOARD_Y + BOARD_H / 2 - 22,
                "堆满了", 26, pal::target, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "%d 分", g.score);
            canvas.textCentered(BOARD_X + BOARD_W / 2, BOARD_Y + BOARD_H / 2 + 14, buf, 16, pal::text);
            canvas.textCentered(BOARD_X + BOARD_W / 2, BOARD_Y + BOARD_H / 2 + 44,
                "按 R 重开", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Tetris · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(2025);
    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (g.dead) {
            if (in.keyPressed(0x52)) g.reset();               // R
        }
        else {
            if (in.keyPressed(0x25) || in.keyPressed(0x41)) g.move(-1, 0);   // ← / A
            if (in.keyPressed(0x27) || in.keyPressed(0x44)) g.move(1, 0);    // → / D
            if (in.keyPressed(0x26) || in.keyPressed(0x57)) g.rotate();      // ↑ / W
            if (in.keyPressed(0x20)) {                                      // 空格：直接落底
                while (g.move(0, 1)) {}
                g.lock();
            }
            g.update(loop.delta(), in);
        }

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}