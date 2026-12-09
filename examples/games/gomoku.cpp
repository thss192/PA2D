// PA2D 示例：五子棋
//
// 玩法：左键落子（你执黑先行），电脑执白。横竖斜任意方向连成五子者胜。
//
// 这个示例想讲两件事：
//     1. 连子判定：从落子点出发，沿四个方向（横、竖、两个斜）分别向两边数，
//        加起来够 5 就赢。不需要扫描整个棋盘。
//     2. 一个"够用"的 AI：对每个空位，分别算"我下这里能形成几个子"和
//        "对手下这里能形成几个子"，挑一个综合分最高的位置 —— 这样它既会
//        进攻也会堵你。不需要搜索整棵博弈树，十几行就能写得挺像样。

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int N = 15;                        // 15x15 棋盘
    const int CELL = 34;                     // 格子间距
    const int BOARD = CELL * (N - 1);        // 棋盘点阵的跨度
    const int BOARD_X = (W - BOARD) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    const int WIN_LEN = 5;

    // 四个方向：横、竖、主对角、副对角。反方向靠取负即可。
    const int DIRS[4][2] = { {1, 0}, {0, 1}, {1, 1}, {1, -1} };

    // ==================== 状态 ====================
    struct Game {
        char  board[N][N] = {};              // 0 = 空，1 = 玩家，2 = 电脑
        char  turn = 1;
        char  winner = 0;                    // 0 未分胜负，1 / 2 / 3（平局）
        int   wins = 0, losses = 0;
        int   lastX = -1, lastY = -1;        // 最后一手，画个标记
        bool  lastLeft = false;

        void reset() {
            for (auto& row : board) for (char& c : row) c = 0;
            turn = 1;
            winner = 0;
            lastX = lastY = -1;
            lastLeft = false;
        }

        bool inBoard(int x, int y) const {
            return x >= 0 && x < N && y >= 0 && y < N;
        }

        // 假设在 (x,y) 落 who 的子，沿某个方向能连成几个
        int countDir(int x, int y, int dx, int dy, char who) const {
            int n = 0;
            for (int s = -1; s <= 1; s += 2) {            // 两个方向各数一遍
                for (int k = 1; k < WIN_LEN; ++k) {
                    const int nx = x + dx * k * s;
                    const int ny = y + dy * k * s;
                    if (!inBoard(nx, ny) || board[ny][nx] != who) break;
                    ++n;
                }
            }
            return n + 1;                                 // 加上自己这一颗
        }

        // 在 (x,y) 落 who 之后，四个方向里最好的那个连子数
        int bestRun(int x, int y, char who) const {
            int best = 0;
            for (const auto& d : DIRS)
                best = std::max(best, countDir(x, y, d[0], d[1], who));
            return best;
        }

        bool place(int x, int y, char who) {
            if (!inBoard(x, y) || board[y][x]) return false;
            board[y][x] = who;
            lastX = x;
            lastY = y;

            if (bestRun(x, y, who) >= WIN_LEN) {
                winner = who;
                if (who == 1) ++wins; else ++losses;
            }
            else if (full()) {
                winner = 3;
            }
            else {
                turn = (who == 1) ? 2 : 1;
            }
            return true;
        }

        bool full() const {
            for (const auto& row : board) for (char c : row) if (!c) return false;
            return true;
        }

        // 电脑选点：先看能不能直接赢，再看要不要堵，最后按综合分挑
        void aiMove() {
            if (winner) return;

            int bestScore = -1;
            int bestX = -1, bestY = -1;

            for (int y = 0; y < N; ++y) {
                for (int x = 0; x < N; ++x) {
                    if (board[y][x]) continue;

                    // 只看已有棋子附近的空位，省得在外圈瞎下
                    if (!nearStone(x, y)) continue;

                    const int mine = bestRun(x, y, 2);      // 我下这里能连几个
                    const int theirs = bestRun(x, y, 1);    // 对手下这里能连几个

                    // 连子数的平方放大差距，并给"堵对手"一点权重
                    const int score = mine * mine * 3 + theirs * theirs * 2;

                    if (score > bestScore) {
                        bestScore = score;
                        bestX = x;
                        bestY = y;
                    }
                }
            }

            if (bestX < 0) {                                 // 棋盘空了之类的兜底
                bestX = N / 2;
                bestY = N / 2;
            }
            place(bestX, bestY, 2);
        }

        // 周围两格内有没有棋子
        bool nearStone(int x, int y) const {
            for (int dy = -2; dy <= 2; ++dy)
                for (int dx = -2; dx <= 2; ++dx) {
                    if (!dx && !dy) continue;
                    const int nx = x + dx, ny = y + dy;
                    if (inBoard(nx, ny) && board[ny][nx]) return true;
                }
            return false;
        }

        void update(const Input& in) {
            const bool left = in.mouseDown(0);
            const bool click = left && !lastLeft;
            lastLeft = left;

            if (!click || winner || turn != 1) return;

            const int mx = in.mouseX(), my = in.mouseY();
            // 换算成最近的那个棋盘点
            const int gx = (int)((mx - BOARD_X + CELL * 0.5f) / CELL);
            const int gy = (int)((my - BOARD_Y + CELL * 0.5f) / CELL);
            if (!inBoard(gx, gy)) return;

            if (!place(gx, gy, 1)) return;               // 这里已经有子了
            if (!winner) aiMove();
        }
    };

    void draw(Canvas& canvas, const Game& g, int mouseX, int mouseY) {
        canvas.clear(pal::bg);

        // ---- 棋盘底 ----
        const int pad = 26;
        canvas.rect((float)(BOARD_X - pad), (float)(BOARD_Y - pad),
            (float)(BOARD + pad * 2), (float)(BOARD + pad * 2),
            Style().fill(0xFF22232F).radius(10));

        // ---- 网格线 ----
        for (int i = 0; i < N; ++i) {
            canvas.line((float)BOARD_X, (float)(BOARD_Y + i * CELL),
                (float)(BOARD_X + BOARD), (float)(BOARD_Y + i * CELL),
                Style().stroke(pal::line).width(1));
            canvas.line((float)(BOARD_X + i * CELL), (float)BOARD_Y,
                (float)(BOARD_X + i * CELL), (float)(BOARD_Y + BOARD),
                Style().stroke(pal::line).width(1));
        }

        // ---- 星位（四个角上的小圆点，围棋棋盘的习惯）----
        const int stars[4][2] = { {3,3}, {11,3}, {3,11}, {11,11} };
        for (const auto& s : stars)
            canvas.circle((float)(BOARD_X + s[0] * CELL), (float)(BOARD_Y + s[1] * CELL),
                3.0f, Style().fill(pal::line));

        // ---- 悬停提示 ----
        if (!g.winner) {
            const int gx = (int)((mouseX - BOARD_X + CELL * 0.5f) / CELL);
            const int gy = (int)((mouseY - BOARD_Y + CELL * 0.5f) / CELL);
            if (g.inBoard(gx, gy) && !g.board[gy][gx])
                canvas.circle((float)(BOARD_X + gx * CELL), (float)(BOARD_Y + gy * CELL),
                    CELL * 0.32f, Style().fill(0x33FFFFFF));
        }

        // ---- 棋子 ----
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                if (!g.board[y][x]) continue;
                const float px = (float)(BOARD_X + x * CELL);
                const float py = (float)(BOARD_Y + y * CELL);
                const bool player = (g.board[y][x] == 1);

                canvas.circle(px, py, CELL * 0.40f,
                    Style().fill(player ? pal::player : pal::text));
                // 高光：左上角一点亮，看起来像石子的反光
                canvas.circle(px - CELL * 0.12f, py - CELL * 0.12f, CELL * 0.11f,
                    Style().fill(player ? pal::playerLit : 0xFFFFFFFF));
            }
        }

        // ---- 最后一手的标记 ----
        if (g.lastX >= 0 && !g.winner) {
            canvas.circle((float)(BOARD_X + g.lastX * CELL), (float)(BOARD_Y + g.lastY * CELL),
                CELL * 0.14f, Style().stroke(pal::target).width(2));
        }

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "五子棋", 19, pal::text, FontStyle::Bold);

        char buf[48];
        std::snprintf(buf, sizeof(buf), "%d 胜 / %d 负", g.wins, g.losses);
        canvas.text(20, 38, buf, 11, pal::dim);

        if (!g.winner) {
            std::snprintf(buf, sizeof(buf), "%s", g.turn == 1 ? "该你了（黑）" : "电脑思考中（白）");
            canvas.textCentered(660, 28, buf, 14,
                g.turn == 1 ? pal::player : pal::text);
        }

        // ---- 结束 ----
        if (g.winner) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));

            const char* msg = (g.winner == 1) ? "你赢了" : (g.winner == 2) ? "电脑赢了" : "和棋";
            const uint32_t color = (g.winner == 1) ? pal::player
                                 : (g.winner == 2) ? pal::target : pal::text;
            canvas.textCentered(W / 2, H / 2 - 24, msg, 32, color, FontStyle::Bold);
            canvas.textCentered(W / 2, H / 2 + 44, "按 R 重开", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Gomoku · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(808);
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
