// PA2D 示例：数独
//
// 玩法：点一个空格，再按 1~9 填数。填错的数和同行/同列/同宫的数字标红。
//       按 S 让电脑用回溯法把整盘解出来 —— 而且是**一步步演示**给你看。
//       按 C 清空重来。
//
// 这个示例想讲一件事：**回溯法**。
//
//     它的骨架只有三句话：
//         找一个空格
//         依次试 1~9，能放就放
//         放下之后继续找下一个空格；如果后面全都不行，就把这一格撤回
//
//     和穷举的区别在于"撤回"：走错一步不用从头再来，退回上一个分叉继续试。
//     数独的搜索空间看着吓人，靠回溯其实一下就跑完了。
//
//     为了让你看见这个过程，这里不直接返回答案，而是把每次"成功填下一格"
//     的顺序记下来，然后按时间一点点播放。

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int N = 9;
    const int CELL = 52;
    const int BOARD = N * CELL;                       // 468
    const int BOARD_X = (W - BOARD) / 2 - 60;         // 左侧留出空间给提示
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    // 右侧的数字键盘（1~9 + 清除）。手机没有键盘，只能靠它填数。
    const int PAD_CELL = 62;
    const int PAD_GAP = 6;
    const int PAD_X = BOARD_X + BOARD + 26;
    const int PAD_Y = BOARD_Y;

    // 要解的题目：0 代表空格
    const int PUZZLE[N][N] = {
        { 5, 3, 0, 0, 7, 0, 0, 0, 0 },
        { 6, 0, 0, 1, 9, 5, 0, 0, 0 },
        { 0, 9, 8, 0, 0, 0, 0, 6, 0 },
        { 8, 0, 0, 0, 6, 0, 0, 0, 3 },
        { 4, 0, 0, 8, 0, 3, 0, 0, 1 },
        { 7, 0, 0, 0, 2, 0, 0, 0, 6 },
        { 0, 6, 0, 0, 0, 0, 2, 8, 0 },
        { 0, 0, 0, 4, 1, 9, 0, 0, 5 },
        { 0, 0, 0, 0, 8, 0, 0, 7, 9 },
    };

    // ==================== 状态 ====================
    struct Game {
        int  cell[N][N] = {};
        int  puzzle[N][N] = {};          // 原始题目，用来区分"题目给的"和"玩家填的"、以及清空时还原
        int  selX = -1, selY = -1;       // 当前选中的格子
        bool solved = false;

        // 演示相关
        bool solving = false;
        std::vector<std::pair<int, int>> steps;   // 回溯成功填写时依次记下的格子
        size_t stepIndex = 0;
        float stepTimer = 0.0f;

        void reset() {
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    puzzle[y][x] = PUZZLE[y][x];
                    cell[y][x] = PUZZLE[y][x];
                }
            selX = selY = -1;
            solved = false;
            solving = false;
            steps.clear();
            stepIndex = 0;
        }

        bool isGiven(int x, int y) const { return puzzle[y][x] != 0; }

        // 在 (x,y) 放 v 会不会冲突（同行 / 同列 / 同宫）
        bool conflict(int x, int y, int v) const {
            for (int i = 0; i < N; ++i) {
                if (i != x && cell[y][i] == v) return true;      // 同一行
                if (i != y && cell[i][x] == v) return true;      // 同一列
            }
            // 同一个 3x3 宫
            const int bx = (x / 3) * 3, by = (y / 3) * 3;
            for (int j = 0; j < 3; ++j)
                for (int i = 0; i < 3; ++i) {
                    const int cx = bx + i, cy = by + j;
                    if ((cx != x || cy != y) && cell[cy][cx] == v) return true;
                }
            return false;
        }

        bool hasEmpty() const {
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (!cell[y][x]) return true;
            return false;
        }

        // ---- 回溯求解 ----
        // 返回 true 表示从这里往后都填好了。
        // 每成功填下一格就记录进 steps，供演示回放。
        bool solve() {
            int x = -1, y = -1;
            for (int j = 0; j < N && y < 0; ++j)
                for (int i = 0; i < N; ++i)
                    if (!cell[j][i]) { x = i; y = j; break; }

            if (y < 0) return true;                  // 没有空格了 —— 解完

            for (int v = 1; v <= 9; ++v) {
                if (conflict(x, y, v)) continue;     // 这一格放不了 v

                cell[y][x] = v;                      // 试着放
                steps.push_back({ x, y });           // 记录，供演示

                if (solve()) return true;            // 后面的都填好了 —— 成功

                cell[y][x] = 0;                      // 后面走不通，撤回
                steps.pop_back();
            }
            return false;                            // 1~9 都试过了，退回上一层
        }

        // 点 S 时启动演示：先算出完整解，再把结果擦掉，按步骤慢慢填回来
        void startSolveDemo() {
            if (solving || solved) return;

            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) cell[y][x] = puzzle[y][x];

            steps.clear();
            solve();                                 // 跑一遍记录顺序

            // 把非题目格擦掉，然后按记录顺序回放
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (!isGiven(x, y)) cell[y][x] = 0;

            stepIndex = 0;
            solving = true;
            stepTimer = 0.0f;
        }

        void update(float dt, const Input& in) {
            // ---- 演示回放 ----
            if (solving) {
                stepTimer += dt;
                const float interval = 0.035f;       // 每 35ms 填一格
                while (stepTimer >= interval && stepIndex < steps.size()) {
                    stepTimer -= interval;
                    const auto p = steps[stepIndex++];
                    // 回放时重新算一次这个数字（记录里只有位置，没有值）
                    for (int v = 1; v <= 9; ++v) {
                        cell[p.second][p.first] = v;
                        if (!conflict(p.first, p.second, v)) break;
                        cell[p.second][p.first] = 0;
                    }
                }
                if (stepIndex >= steps.size()) {
                    solving = false;
                    solved = !hasEmpty();
                }
                return;
            }

            // ---- 键盘：1~9 填数，删除键清空 ----
            if (selX >= 0 && !isGiven(selX, selY)) {
                for (int v = 1; v <= 9; ++v) {
                    const int key = 0x31 + (v - 1);       // '1' ~ '9'
                    if (in.keyPressed(key)) {
                        cell[selY][selX] = (cell[selY][selX] == v) ? 0 : v;
                        solved = !hasEmpty() && !hasAnyConflict();
                    }
                }
                if (in.keyPressed(0x2E) || in.keyPressed(0x20)) cell[selY][selX] = 0;   // Delete / 空格
            }

            if (in.keyPressed(0x43)) reset();             // C 清空
            if (in.keyPressed(0x53)) startSolveDemo();    // S 演示求解

            // ---- 鼠标：点数字键盘，或点棋盘选格子 ----
            if (!in.mouseDown(0) || solving) return;
            const int mx = in.mouseX(), my = in.mouseY();

            const int pad = padAt(mx, my);
            if (pad >= 0) {
                if (selX >= 0 && !isGiven(selX, selY)) {
                    cell[selY][selX] = (pad == 0) ? 0 : pad;   // 0 表示"清除"
                    solved = !hasEmpty() && !hasAnyConflict();
                }
                return;
            }

            if (mx >= BOARD_X && my >= BOARD_Y &&
                mx < BOARD_X + BOARD && my < BOARD_Y + BOARD) {
                selX = (mx - BOARD_X) / CELL;
                selY = (my - BOARD_Y) / CELL;
            }
        }

        // 鼠标落在数字键盘的哪一格？
        // 返回 1~9 表示点中了那个数字，0 表示"清除"，-1 表示没点中键盘。
        static int padAt(int mx, int my) {
            for (int i = 0; i < 9; ++i) {
                const int px = PAD_X + (i % 3) * (PAD_CELL + PAD_GAP);
                const int py = PAD_Y + (i / 3) * (PAD_CELL + PAD_GAP);
                if (mx >= px && mx < px + PAD_CELL && my >= py && my < py + PAD_CELL)
                    return i + 1;
            }
            const int py = PAD_Y + 3 * (PAD_CELL + PAD_GAP);
            const int w = 3 * PAD_CELL + 2 * PAD_GAP;
            if (mx >= PAD_X && mx < PAD_X + w && my >= py && my < py + PAD_CELL) return 0;
            return -1;
        }

        // 盘面上有没有冲突的数（临时把自己清掉再查，否则会跟自己撞上）
        bool hasAnyConflict() {
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    const int v = cell[y][x];
                    if (!v) continue;
                    cell[y][x] = 0;
                    const bool bad = conflict(x, y, v);
                    cell[y][x] = v;
                    if (bad) return true;
                }
            return false;
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---- 棋盘底 ----
        canvas.rect((float)BOARD_X - 6, (float)BOARD_Y - 6,
            (float)BOARD + 12, (float)BOARD + 12,
            Style().fill(pal::surface).radius(8));

        // ---- 选中的格子 ----
        if (g.selX >= 0)
            canvas.rect((float)(BOARD_X + g.selX * CELL), (float)(BOARD_Y + g.selY * CELL),
                (float)CELL, (float)CELL, Style().fill(0x3389B4FA));

        // ---- 数字 ----
        char buf[8];
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const int v = g.cell[y][x];
                if (!v) continue;

                const bool given = g.isGiven(x, y);
                // 冲突的数字标红，一眼看得出哪里填错了
                const bool bad = !given && g.conflict(x, y, v);

                std::snprintf(buf, sizeof(buf), "%d", v);
                canvas.textCentered(BOARD_X + x * CELL + CELL / 2,
                    BOARD_Y + y * CELL + CELL / 2,
                    buf, 26,
                    given ? pal::text : (bad ? pal::target : pal::player),
                    given ? FontStyle::Bold : FontStyle::Regular);
            }
        }

        // ---- 网格线：每三格加粗一次 ----
        for (int i = 0; i <= N; ++i) {
            const float px = (float)(BOARD_X + i * CELL);
            const float py = (float)(BOARD_Y + i * CELL);
            const bool thick = (i % 3 == 0);
            canvas.line(px, (float)BOARD_Y, px, (float)(BOARD_Y + BOARD),
                Style().stroke(thick ? pal::line : 0xFF23242F).width(thick ? 3 : 1));
            canvas.line((float)BOARD_X, py, (float)(BOARD_X + BOARD), py,
                Style().stroke(thick ? pal::line : 0xFF23242F).width(thick ? 3 : 1));
        }

        // ---- 数字键盘 ----
        // 手机上没有键盘，光靠点击根本填不了数；桌面端用鼠标点也比按键直观。
        for (int i = 0; i < 9; ++i) {
            const int px = PAD_X + (i % 3) * (PAD_CELL + PAD_GAP);
            const int py = PAD_Y + (i / 3) * (PAD_CELL + PAD_GAP);
            canvas.rect((float)px, (float)py, (float)PAD_CELL, (float)PAD_CELL,
                Style().fill(pal::raised).radius(10));
            std::snprintf(buf, sizeof(buf), "%d", i + 1);
            canvas.textCentered(px + PAD_CELL / 2, py + PAD_CELL / 2, buf, 26,
                pal::text, FontStyle::Bold);
        }
        {
            const int py = PAD_Y + 3 * (PAD_CELL + PAD_GAP);
            const int w = 3 * PAD_CELL + 2 * PAD_GAP;
            canvas.rect((float)PAD_X, (float)py, (float)w, (float)PAD_CELL,
                Style().fill(pal::raised).radius(10));
            canvas.textCentered(PAD_X + w / 2, py + PAD_CELL / 2, "清除", 20, pal::dim);
        }

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "数独", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "1~9 填数 · 空格清格 · C 清空 · S 演示回溯求解", 11, pal::dim);

        if (g.solving) {
            std::snprintf(buf, sizeof(buf), "%d / %d", (int)g.stepIndex, (int)g.steps.size());
            canvas.textCentered(700, 26, buf, 18, pal::info, FontStyle::Bold);
            canvas.textCentered(700, 46, "回溯中", 11, pal::dim);
        }
        else if (g.solved) {
            canvas.textCentered(700, 28, "完成", 20, pal::player, FontStyle::Bold);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Sudoku · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}