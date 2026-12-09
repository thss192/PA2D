// PA2D 示例：迷宫
//
// 玩法：方向键 / WASD 走到右下角的出口。按 H 显示一条最短路提示。
//
// 这个示例想讲两个最基础的图算法，而且它们刚好一正一反：
//
//     1. DFS（深度优先）—— 用来**生成**迷宫。
//        从起点出发，随机挑一个还没去过的邻居，打通墙、走过去；
//        走投无路就退回上一个格子。这样长出来的迷宫一定连通、没有环。
//
//     2. BFS（广度优先）—— 用来**求解**迷宫。
//        从起点一层一层往外扩，第一次碰到终点时走过的路径就是最短的。
//
//     同样是"遍历图"，DFS 用栈（后进先出）、BFS 用队列（先进先出），
//     差别只在这一点，结果就完全不同。

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <queue>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int COLS = 21;
    const int ROWS = 15;
    const int CELL = 36;
    const int BOARD_X = (W - COLS * CELL) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - ROWS * CELL) / 2;

    // 每格用 4 个二进制位表示四面墙
    enum Wall { N = 1, E = 2, S = 4, W_ = 8 };

    const int DX[4] = { 0, 1, 0, -1 };       // 对应 N E S W
    const int DY[4] = { -1, 0, 1, 0 };
    const int WALL[4] = { N, E, S, W_ };
    const int OPPOSITE[4] = { S, W_, N, E };

    // ==================== 状态 ====================
    struct Game {
        unsigned char wall[ROWS][COLS] = {};   // 每格保留的墙
        int  playerX = 0, playerY = 0;
        int  goalX = COLS - 1, goalY = ROWS - 1;
        bool won = false;
        bool showPath = false;
        std::vector<std::pair<int, int>> path;  // BFS 算出来的提示路径

        bool inBoard(int x, int y) const {
            return x >= 0 && x < COLS && y >= 0 && y < ROWS;
        }

        void reset() {
            // 一开始每格四面都有墙
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x)
                    wall[y][x] = N | E | S | W_;

            carve();                            // DFS 打通通路
            playerX = playerY = 0;
            goalX = COLS - 1;
            goalY = ROWS - 1;
            won = false;
            showPath = false;
            solve();                            // 先把提示路径算好备用
        }

        // ---- DFS 生成：用显式栈，避免递归太深 ----
        void carve() {
            bool visited[ROWS][COLS] = {};
            std::vector<std::pair<int, int>> stack;
            stack.push_back({ 0, 0 });
            visited[0][0] = true;

            while (!stack.empty()) {
                const auto cur = stack.back();
                const int cx = cur.first, cy = cur.second;

                // 收集所有还没去过的邻居
                int dirs[4], n = 0;
                for (int d = 0; d < 4; ++d) {
                    const int nx = cx + DX[d], ny = cy + DY[d];
                    if (inBoard(nx, ny) && !visited[ny][nx]) dirs[n++] = d;
                }

                if (n == 0) {                   // 走投无路，退回上一格
                    stack.pop_back();
                    continue;
                }

                const int d = dirs[std::rand() % n];
                const int nx = cx + DX[d], ny = cy + DY[d];

                // 打通两格之间的墙
                wall[cy][cx] &= (unsigned char)~WALL[d];
                wall[ny][nx] &= (unsigned char)~OPPOSITE[d];

                visited[ny][nx] = true;
                stack.push_back({ nx, ny });
            }
        }

        // 从 (sx,sy) 走到 (gx,gy) 有没有墙
        bool canMove(int x, int y, int d) const {
            if (wall[y][x] & WALL[d]) return false;
            return inBoard(x + DX[d], y + DY[d]);
        }

        // ---- BFS 求最短路 ----
        void solve() {
            path.clear();
            int dist[ROWS][COLS];
            std::pair<int, int> from[ROWS][COLS];
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x) { dist[y][x] = -1; from[y][x] = { -1, -1 }; }

            std::queue<std::pair<int, int>> q;      // BFS 用队列：先进先出
            q.push({ 0, 0 });
            dist[0][0] = 0;

            while (!q.empty()) {
                const auto cur = q.front();
                q.pop();
                const int cx = cur.first, cy = cur.second;

                if (cx == goalX && cy == goalY) break;

                for (int d = 0; d < 4; ++d) {
                    if (!canMove(cx, cy, d)) continue;
                    const int nx = cx + DX[d], ny = cy + DY[d];
                    if (dist[ny][nx] >= 0) continue;      // 走过了
                    dist[ny][nx] = dist[cy][cx] + 1;
                    from[ny][nx] = { cx, cy };
                    q.push({ nx, ny });
                }
            }

            // 沿 from 往回倒，得到从起点到终点的路径
            if (dist[goalY][goalX] < 0) return;
            int x = goalX, y = goalY;
            while (!(x == 0 && y == 0)) {
                path.push_back({ x, y });
                const auto f = from[y][x];
                x = f.first;
                y = f.second;
                if (x < 0) break;
            }
            path.push_back({ 0, 0 });
        }

        void update(const Input& in) {
            if (won) return;

            if (in.keyPressed(0x48)) showPath = !showPath;     // H 切换提示

            int d = -1;
            if (in.keyPressed(0x26) || in.keyPressed(0x57)) d = 0;   // ↑ / W
            if (in.keyPressed(0x27) || in.keyPressed(0x44)) d = 1;   // → / D
            if (in.keyPressed(0x28) || in.keyPressed(0x53)) d = 2;   // ↓ / S
            if (in.keyPressed(0x25) || in.keyPressed(0x41)) d = 3;   // ← / A
            if (d < 0) return;

            if (!canMove(playerX, playerY, d)) return;              // 撞墙
            playerX += DX[d];
            playerY += DY[d];

            if (playerX == goalX && playerY == goalY) won = true;
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---- 出口 ----
        canvas.rect((float)(BOARD_X + g.goalX * CELL), (float)(BOARD_Y + g.goalY * CELL),
            (float)CELL, (float)CELL, Style().fill(0x33F38BA8).radius(4));

        // ---- 提示路径：一串小圆点 ----
        if (g.showPath) {
            for (const auto& p : g.path) {
                canvas.circle((float)(BOARD_X + p.first * CELL + CELL * 0.5f),
                    (float)(BOARD_Y + p.second * CELL + CELL * 0.5f),
                    CELL * 0.10f, Style().fill(0x6689B4FA));
            }
        }

        // ---- 墙 ----
        for (int y = 0; y < ROWS; ++y) {
            for (int x = 0; x < COLS; ++x) {
                const float px = (float)(BOARD_X + x * CELL);
                const float py = (float)(BOARD_Y + y * CELL);
                const unsigned char w = g.wall[y][x];

                if (w & N)  canvas.line(px, py, px + CELL, py, Style().stroke(pal::line).width(3));
                if (w & W_) canvas.line(px, py, px, py + CELL, Style().stroke(pal::line).width(3));
                if ((w & S) && y == ROWS - 1)
                    canvas.line(px, py + CELL, px + CELL, py + CELL, Style().stroke(pal::line).width(3));
                if ((w & E) && x == COLS - 1)
                    canvas.line(px + CELL, py, px + CELL, py + CELL, Style().stroke(pal::line).width(3));
            }
        }

        // ---- 玩家 ----
        canvas.circle((float)(BOARD_X + g.playerX * CELL + CELL * 0.5f),
            (float)(BOARD_Y + g.playerY * CELL + CELL * 0.5f),
            CELL * 0.28f, Style().fill(pal::player));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "迷宫", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "方向键 / WASD 移动 · H 显示最短路", 11, pal::dim);

        char buf[48];
        std::snprintf(buf, sizeof(buf), "%d 步", (int)g.path.size() - 1);
        canvas.textCentered(680, 26, buf, 18, pal::info, FontStyle::Bold);
        canvas.textCentered(680, 46, "最短路径", 11, pal::dim);

        if (g.showPath) canvas.textCentered(600, 26, "提示中", 13, pal::info);

        // ---- 到达 ----
        if (g.won) {
            canvas.rect((float)W / 2 - 160, (float)H / 2 - 66, 320, 132,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 20, "走出去了", 30, pal::player, FontStyle::Bold);
            canvas.textCentered(W / 2, H / 2 + 42, "按 R 换一个迷宫", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Maze · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(2026);
    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x52)) g.reset();     // R
        g.update(in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}