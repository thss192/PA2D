// PA2D 示例：数字华容道（15 拼图）
//
// 玩法：点空格旁边的数字把它滑过去，把 1~15 按顺序排好就赢。
//
// 这个示例想讲一件事：**洗牌不能随便打乱**。
//
//     如果把 16 个数字随机排列，大概有一半的局面是「永远也拼不回来」的。
//     正确做法是：从已完成的状态出发，做几百次随机的合法移动。
//     因为每一步都是可逆的，所以得到的任意局面一定可解。
//
// 另一个小点是点击的处理：只需要判断「点到的是不是空格的四邻居」，
// 是就交换，不需要记录拖拽之类的东西。

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <utility>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int N = 4;                         // 4x4
    const int CELL = 116;
    const int GAP = 8;
    const int BOARD = N * CELL;
    const int BOARD_X = (W - BOARD) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    // ==================== 状态 ====================
    struct Game {
        int  tile[N][N];                     // 0 代表空格
        int  blankX = 0, blankY = 0;
        int  moves = 0;
        bool won = false;
        bool lastLeft = false;               // 鼠标边沿检测

        void reset() {
            // 先从完成态开始
            int v = 1;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    tile[y][x] = (v == N * N) ? 0 : v++;
            blankX = blankY = N - 1;
            moves = 0;
            won = false;
            lastLeft = false;

            // 再随机走几百步把它打乱 —— 这样保证一定能拼回去
            int prev = -1;
            for (int i = 0; i < 400; ++i) {
                // 收集空格能去的方向
                int dirs[4][2];
                int n = 0;
                if (blankX > 0)     { dirs[n][0] = -1; dirs[n][1] = 0; ++n; }
                if (blankX < N - 1) { dirs[n][0] = 1;  dirs[n][1] = 0; ++n; }
                if (blankY > 0)     { dirs[n][0] = 0;  dirs[n][1] = -1; ++n; }
                if (blankY < N - 1) { dirs[n][0] = 0;  dirs[n][1] = 1;  ++n; }

                // 别原地来回走，那样打乱得很慢
                int pick = std::rand() % n;
                if (n > 1 && pick == prev) pick = (pick + 1) % n;
                prev = pick;

                swapWith(dirs[pick][0], dirs[pick][1]);
            }
            moves = 0;
        }

        // 把空格和它某个方向的邻居交换
        void swapWith(int dx, int dy) {
            const int nx = blankX + dx, ny = blankY + dy;
            if (nx < 0 || nx >= N || ny < 0 || ny >= N) return;
            std::swap(tile[blankY][blankX], tile[ny][nx]);
            blankX = nx;
            blankY = ny;
        }

        void checkWin() {
            int v = 1;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    if (x == N - 1 && y == N - 1) { if (tile[y][x] != 0) return; }
                    else if (tile[y][x] != v++) return;
                }
            won = true;
        }

        void update(const Input& in) {
            const bool left = in.mouseDown(0);
            const bool click = left && !lastLeft;
            lastLeft = left;

            if (!click || won) return;

            const int mx = in.mouseX(), my = in.mouseY();
            if (mx < BOARD_X || my < BOARD_Y || mx >= BOARD_X + BOARD || my >= BOARD_Y + BOARD) return;

            const int gx = (mx - BOARD_X) / CELL;
            const int gy = (my - BOARD_Y) / CELL;

            // 点到的是不是空格的四邻居？是就滑过去
            const int dx = gx - blankX;
            const int dy = gy - blankY;
            if (std::abs(dx) + std::abs(dy) != 1) return;      // 必须相邻（曼哈顿距离 1）

            swapWith(dx, dy);
            ++moves;
            checkWin();
        }
    };

    void draw(Canvas& canvas, const Game& g, int mouseX, int mouseY) {
        canvas.clear(pal::bg);

        // 棋盘底
        canvas.rect((float)BOARD_X - 8, (float)BOARD_Y - 8,
            (float)BOARD + 16, (float)BOARD + 16,
            Style().fill(pal::surface).radius(14));

        // 哪些格子能点（空格的邻居）
        int hoverX = -1, hoverY = -1;
        if (mouseX >= BOARD_X && mouseY >= BOARD_Y) {
            const int gx = (mouseX - BOARD_X) / CELL;
            const int gy = (mouseY - BOARD_Y) / CELL;
            if (gx >= 0 && gx < N && gy >= 0 && gy < N &&
                std::abs(gx - g.blankX) + std::abs(gy - g.blankY) == 1) {
                hoverX = gx;
                hoverY = gy;
            }
        }

        char buf[8];
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int v = g.tile[y][x];
                if (v == 0) continue;                        // 空格不画

                const float px = (float)(BOARD_X + x * CELL);
                const float py = (float)(BOARD_Y + y * CELL);

                const bool hover = (x == hoverX && y == hoverY);
                const uint32_t fill = hover ? pal::playerLit : pal::raised;

                canvas.rect(px + GAP * 0.5f, py + GAP * 0.5f,
                    CELL - GAP, CELL - GAP,
                    Style().fill(fill).radius(10));

                // 数字：越大字号越小，避免三位数撑破格子
                std::snprintf(buf, sizeof(buf), "%d", v);
                const int size = (v < 10) ? 46 : 38;
                canvas.textCentered((int)(px + CELL * 0.5f), (int)(py + CELL * 0.5f),
                    buf, size, hover ? pal::surface : pal::text, FontStyle::Bold);
            }
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "数字华容道", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "点空格旁边的数字", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.moves);
        canvas.textCentered(700, 26, buf, 20, pal::info, FontStyle::Bold);
        canvas.textCentered(700, 46, "步数", 11, pal::dim);

        canvas.textCentered(600, 26, "R", 20, pal::dim, FontStyle::Bold);
        canvas.textCentered(600, 46, "重开", 11, pal::dim);

        // ---------------- 胜利 ----------------
        if (g.won) {
            canvas.rect((float)BOARD_X, (float)(BOARD_Y + BOARD / 2 - 70),
                (float)BOARD, 140,
                Style().fill(0xE6181825).radius(14).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 - 22, "拼好了", 30, pal::player, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "用了 %d 步", g.moves);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 16, buf, 16, pal::text);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 46, "按 R 再来一局", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "15 Puzzle · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(777);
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