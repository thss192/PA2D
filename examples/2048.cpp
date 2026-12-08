// PA2D 示例：2048
//
// 玩法：方向键滑动，相同的数字撞在一起会合并成两倍。凑出 2048 就赢，
//       格子填满且无法再合并就结束。
//
// 这个示例想讲一件事：把「二维网格的操作」化简成一维。
//
//     滑动一列，其实就是把这一列的 4 个数字排成一行，做一次「压缩 + 合并」，
//     再放回去。四个方向的区别只在于「读出来的顺序」和「写回去的方向」。
//     所以真正需要写的逻辑只有 slide() 一个函数，其余都是搬运。
//
// 按键：方向键 / WASD 滑动    R 重开

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ---------------- 场地 ----------------
    const int W = 800, H = 600;
    const int N = 4;                         // 4x4 棋盘
    const int CELL = 110;                    // 格子边长
    const int GAP = 14;                      // 格子间距
    const int BOARD = N * CELL + (N + 1) * GAP;
    const int BOARD_X = (W - BOARD) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    // ---------------- 状态 ----------------
    struct Game {
        int  cell[N][N] = {};
        int  score = 0;
        int  best = 0;
        bool won = false;
        bool over = false;

        void reset() {
            best = std::max(best, score);
            score = 0;
            won = false;
            over = false;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) cell[y][x] = 0;
            spawn();
            spawn();
        }

        // 在一个空格子里随机放 2（90%）或 4（10%）
        void spawn() {
            std::vector<std::pair<int, int>> empty;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (cell[y][x] == 0) empty.push_back({ x, y });
            if (empty.empty()) return;
            const auto p = empty[std::rand() % empty.size()];
            cell[p.second][p.first] = (std::rand() % 10 == 0) ? 4 : 2;
        }

        // ---- 核心：把一行 4 个数向左压缩并合并 ----
        // 返回是否真的发生了变化；合并得到的分数累加进 gained。
        static bool slide(int v[N], int& gained) {
            int  out[N] = { 0, 0, 0, 0 };
            bool merged[N] = { false, false, false, false };
            int  n = 0;                         // 已经放到 out 里的个数

            for (int i = 0; i < N; ++i) {
                if (v[i] == 0) continue;        // 空位直接跳过
                if (n > 0 && out[n - 1] == v[i] && !merged[n - 1]) {
                    // 和前一个相同，且那个还没合并过 —— 合并
                    out[n - 1] *= 2;
                    gained += out[n - 1];
                    merged[n - 1] = true;       // 标记，避免连锁合并
                }
                else {
                    out[n] = v[i];
                    ++n;
                }
            }

            bool changed = false;
            for (int i = 0; i < N; ++i) {
                if (v[i] != out[i]) changed = true;
                v[i] = out[i];
            }
            return changed;
        }

        // dir: 0 左, 1 右, 2 上, 3 下
        void move(int dir) {
            if (over) return;

            int gained = 0;
            bool changed = false;

            for (int i = 0; i < N; ++i) {
                int line[N];

                // 1. 按方向把这一行/列读出来，让「滑动的目标端」排在前面
                for (int j = 0; j < N; ++j) {
                    const int k = (dir == 1 || dir == 3) ? (N - 1 - j) : j;
                    line[j] = (dir <= 1) ? cell[i][k] : cell[k][i];   // 左右读行，上下读列
                }

                // 2. 压缩合并
                if (slide(line, gained)) changed = true;

                // 3. 按同样的顺序写回去
                for (int j = 0; j < N; ++j) {
                    const int k = (dir == 1 || dir == 3) ? (N - 1 - j) : j;
                    if (dir <= 1) cell[i][k] = line[j];
                    else          cell[k][i] = line[j];
                }
            }

            if (!changed) return;

            score += gained;
            spawn();

            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (cell[y][x] >= 2048) won = true;

            if (!canMove()) over = true;
        }

        // 还有空格，或者相邻有相同的数字，就还能走
        bool canMove() const {
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    if (cell[y][x] == 0) return true;
                    if (x + 1 < N && cell[y][x] == cell[y][x + 1]) return true;
                    if (y + 1 < N && cell[y][x] == cell[y + 1][x]) return true;
                }
            return false;
        }
    };

    // 数字越大越"热"：灰 → 蓝 → 紫 → 粉 → 黄 → 绿
    uint32_t tileColor(int value) {
        switch (value) {
        case 0:    return pal::bg;
        case 2:    return pal::raised;
        case 4:    return 0xFF3D3F55;
        case 8:    return pal::info;
        case 16:   return pal::extra;
        case 32:   return pal::target;
        case 64:   return pal::reward;
        case 128:  return pal::player;
        case 256:  return pal::playerLit;
        default:   return 0xFF94E2D5;       // 更大的用青绿，和 256 区分开
        }
    }

    // 亮底用深色字，暗底用浅色字
    uint32_t tileTextColor(int value) {
        return (value >= 4) ? pal::surface : pal::text;
    }

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---------------- 棋盘底 ----------------
        canvas.rect((float)BOARD_X, (float)BOARD_Y, (float)BOARD, (float)BOARD,
            Style().fill(pal::surface).radius(12));

        // 空格子先画出来，让棋盘结构可见
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (g.cell[y][x] == 0)
                    canvas.rect((float)(BOARD_X + GAP + x * (CELL + GAP)),
                        (float)(BOARD_Y + GAP + y * (CELL + GAP)),
                        (float)CELL, (float)CELL,
                        Style().fill(0xFF23242F).radius(8));

        // ---------------- 数字块 ----------------
        char buf[16];
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int v = g.cell[y][x];
                if (v == 0) continue;

                const float px = (float)(BOARD_X + GAP + x * (CELL + GAP));
                const float py = (float)(BOARD_Y + GAP + y * (CELL + GAP));

                canvas.rect(px, py, (float)CELL, (float)CELL,
                    Style().fill(tileColor(v)).radius(8));

                // 位数越多字号越小，避免撑破格子
                std::snprintf(buf, sizeof(buf), "%d", v);
                const int digits = (int)std::snprintf(nullptr, 0, "%d", v);
                const int fontSize = (digits <= 2) ? 44 : (digits == 3 ? 36 : 28);

                canvas.textCentered((int)(px + CELL * 0.5f), (int)(py + CELL * 0.5f),
                    buf, fontSize, tileTextColor(v), FontStyle::Bold);
            }
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "2048", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "方向键 / WASD", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.textCentered(600, 26, buf, 20, pal::reward, FontStyle::Bold);
        canvas.textCentered(600, 46, "分数", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", std::max(g.best, g.score));
        canvas.textCentered(700, 26, buf, 20, pal::text, FontStyle::Bold);
        canvas.textCentered(700, 46, "最高", 11, pal::dim);

        // ---------------- 结束 / 胜利 ----------------
        if (g.over || g.won) {
            canvas.rect((float)BOARD_X, (float)(BOARD_Y + BOARD / 2 - 80),
                (float)BOARD, 160,
                Style().fill(0xE6181825).radius(14).stroke(pal::line).width(2));

            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 - 32,
                g.won ? "2048 达成" : "无路可走", 32,
                g.won ? pal::player : pal::target, FontStyle::Bold);

            std::snprintf(buf, sizeof(buf), "本局 %d 分", g.score);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 8, buf, 16, pal::text);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 42, "按 R 重开", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "2048 · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x25) || in.keyPressed(0x41)) g.move(0);   // ← / A
        if (in.keyPressed(0x27) || in.keyPressed(0x44)) g.move(1);   // → / D
        if (in.keyPressed(0x26) || in.keyPressed(0x57)) g.move(2);   // ↑ / W
        if (in.keyPressed(0x28) || in.keyPressed(0x53)) g.move(3);   // ↓ / S
        if (in.keyPressed(0x52)) g.reset();                          // R

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}