// PA2D 示例：井字棋
//
// 玩法：左键点空格子下 X，电脑下 O。三子连成一线者胜。
//
// 这个示例想讲两件事：
//     1. 胜负判定不要写成一堆 if。八个可能的三连线（3 行 + 3 列 + 2 对角）
//        用一张表列出来，再循环检查 —— 短、不容易漏。
//     2. 简单 AI 的思路：先看自己能不能赢，再看能不能挡住对方，
//        最后才按「中心 > 角 > 边」的位置价值来选。三层判断就够难对付了。
//
// 按键：R 重开

#include <pa2d.h>

#include "palette.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int CELL = 140;
    const int BOARD = CELL * 3;
    const int BOARD_X = (W - BOARD) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    // 八个可能的三连线，每项是 3 个格子编号（0~8，按行优先）
    const int LINES[8][3] = {
        { 0, 1, 2 }, { 3, 4, 5 }, { 6, 7, 8 },   // 三行
        { 0, 3, 6 }, { 1, 4, 7 }, { 2, 5, 8 },   // 三列
        { 0, 4, 8 }, { 2, 4, 6 }                 // 两条对角
    };

    // 位置价值：中心最好，角次之，边最差
    const int CELL_VALUE[9] = {
        3, 2, 3,
        2, 4, 2,
        3, 2, 3
    };

    // ==================== 状态 ====================
    struct Game {
        char board[9];            // 0 = 空，'X' = 玩家，'O' = 电脑
        char turn;                // 轮到谁
        char winner;              // 0 = 还没人赢，'X' / 'O' / 'D'（平局）
        int  wins = 0, losses = 0, draws = 0;
        bool lastLeft = false;    // 鼠标边沿检测

        void reset() {
            for (char& c : board) c = 0;
            turn = 'X';
            winner = 0;
            lastLeft = false;
        }

        bool inBoard(int x, int y) const {
            return x >= 0 && x < 3 && y >= 0 && y < 3;
        }

        // 返回赢了的一方；没人赢返回 0
        char checkWinner() const {
            for (const auto& line : LINES) {
                const char a = board[line[0]];
                if (a && a == board[line[1]] && a == board[line[2]]) return a;
            }
            return 0;
        }

        bool full() const {
            for (char c : board) if (!c) return false;
            return true;
        }

        void place(int index, char who) {
            if (index < 0 || index > 8 || board[index]) return;
            board[index] = who;

            const char w = checkWinner();
            if (w) {
                winner = w;
                if (w == 'X') ++wins; else ++losses;
            }
            else if (full()) {
                winner = 'D';
                ++draws;
            }
            else {
                turn = (who == 'X') ? 'O' : 'X';
            }
        }

        // 找一个位置，让 who 放下去就能连成线；找不到返回 -1
        // 做法很直白：逐个空格试着放一下、看赢不赢、再撤回。
        int findWinningMove(char who) {
            for (int i = 0; i < 9; ++i) {
                if (board[i]) continue;
                board[i] = who;
                const bool win = (checkWinner() == who);
                board[i] = 0;                      // 撤回，棋盘恢复原样
                if (win) return i;
            }
            return -1;
        }

        // 电脑的一步：能赢就赢，不然就堵，再不然按位置价值挑
        void aiMove() {
            if (winner) return;

            int move = findWinningMove('O');          // 1. 自己能赢吗
            if (move < 0) move = findWinningMove('X'); // 2. 对方要赢了吗，堵住
            if (move < 0) {
                // 3. 按位置价值挑一个空格
                int bestValue = -1;
                for (int i = 0; i < 9; ++i) {
                    if (board[i]) continue;
                    if (CELL_VALUE[i] > bestValue) {
                        bestValue = CELL_VALUE[i];
                        move = i;
                    }
                }
            }

            if (move >= 0) place(move, 'O');
        }

        void update(const Input& in) {
            const bool left = in.mouseDown(0);
            const bool click = left && !lastLeft;     // 边沿检测
            lastLeft = left;

            if (!click || winner || turn != 'X') return;

            // 画布坐标 → 格子编号
            const int mx = in.mouseX(), my = in.mouseY();
            if (mx < BOARD_X || my < BOARD_Y) return;
            const int gx = (mx - BOARD_X) / CELL;
            const int gy = (my - BOARD_Y) / CELL;
            if (!inBoard(gx, gy)) return;

            const int idx = gy * 3 + gx;
            if (board[idx]) return;

            place(idx, 'X');
            if (!winner) aiMove();               // 玩家走完，电脑跟着走
        }
    };

    // ==================== 绘制 ====================
    void draw(Canvas& canvas, const Game& g, int mouseX, int mouseY) {
        canvas.clear(pal::bg);

        // 棋盘底
        canvas.rect((float)BOARD_X, (float)BOARD_Y, (float)BOARD, (float)BOARD,
            Style().fill(pal::surface).radius(14));

        // 悬停高亮：鼠标停在空格子上时，格子稍微亮一点
        int hover = -1;
        const int mx = mouseX, my = mouseY;
        if (mx >= BOARD_X && my >= BOARD_Y) {
            const int gx = (mx - BOARD_X) / CELL;
            const int gy = (my - BOARD_Y) / CELL;
            if (g.inBoard(gx, gy) && !g.board[gy * 3 + gx]) hover = gy * 3 + gx;
        }

        for (int i = 0; i < 9; ++i) {
            const int gx = i % 3, gy = i / 3;
            const float px = (float)(BOARD_X + gx * CELL);
            const float py = (float)(BOARD_Y + gy * CELL);

            if (i == hover && !g.winner)
                canvas.rect(px + 4.0f, py + 4.0f, CELL - 8.0f, CELL - 8.0f,
                    Style().fill(0xFF26273A).radius(10));

            // X：两条线
            if (g.board[i] == 'X') {
                const float m = CELL * 0.28f;
                canvas.line(px + m, py + m, px + CELL - m, py + CELL - m,
                    Style().stroke(pal::player).width(9));
                canvas.line(px + CELL - m, py + m, px + m, py + CELL - m,
                    Style().stroke(pal::player).width(9));
            }
            // O：一个圆环
            else if (g.board[i] == 'O') {
                canvas.circle(px + CELL * 0.5f, py + CELL * 0.5f, CELL * 0.26f,
                    Style().stroke(pal::target).width(9));
            }
        }

        // 分隔线
        for (int i = 1; i < 3; ++i) {
            canvas.line((float)(BOARD_X + i * CELL), (float)BOARD_Y,
                (float)(BOARD_X + i * CELL), (float)(BOARD_Y + BOARD),
                Style().stroke(pal::line).width(2));
            canvas.line((float)BOARD_X, (float)(BOARD_Y + i * CELL),
                (float)(BOARD_X + BOARD), (float)(BOARD_Y + i * CELL),
                Style().stroke(pal::line).width(2));
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "井字棋", 19, pal::text, FontStyle::Bold);

        char buf[48];
        std::snprintf(buf, sizeof(buf), "%d 胜 / %d 平 / %d 负", g.wins, g.draws, g.losses);
        canvas.text(20, 38, buf, 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.wins);
        canvas.textCentered(650, 26, buf, 20, pal::player, FontStyle::Bold);
        canvas.textCentered(650, 46, "胜", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.draws);
        canvas.textCentered(710, 26, buf, 20, pal::text, FontStyle::Bold);
        canvas.textCentered(710, 46, "平", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.losses);
        canvas.textCentered(770, 26, buf, 20, pal::target, FontStyle::Bold);
        canvas.textCentered(770, 46, "负", 11, pal::dim);

        // ---------------- 结束 ----------------
        if (g.winner) {
            canvas.rect((float)BOARD_X, (float)(BOARD_Y + BOARD / 2 - 70),
                (float)BOARD, 140,
                Style().fill(0xE6181825).radius(14).stroke(pal::line).width(2));

            const char* msg = (g.winner == 'X') ? "你赢了" : (g.winner == 'O') ? "电脑赢了" : "平局";
            const uint32_t color = (g.winner == 'X') ? pal::player
                                 : (g.winner == 'O') ? pal::target : pal::text;
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 - 20, msg, 30, color, FontStyle::Bold);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 40, "按 R 重开", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Tic-Tac-Toe · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x52)) g.reset();     // R
        g.update(in);

        draw(canvas, g, in.mouseX(), in.mouseY());
        loop.present(canvas);
    }
    return 0;
}
