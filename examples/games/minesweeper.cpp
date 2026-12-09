// PA2D 示例：扫雷
//
// 玩法：左键翻开格子，右键插旗。翻到地雷就输，把所有非雷格子翻完就赢。
//       第一次点击保证安全（会把雷挪走），这是扫雷的老规矩。
//
// 这个示例想讲两件事：
//     1. 鼠标的「边沿检测」。Input 只提供 mouseDown()（当前是否按着），
//        没有 mousePressed()。要判断"刚按下"这一下，得自己记住上一帧的状态。
//     2. 递归展开。翻到空格子时要把周围一起翻开，很容易写成深递归。
//        这里用显式栈（vector 当栈用）来做，逻辑一样但不会爆栈。
//
// 按键：R 重开

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int COLS = 14;
    const int ROWS = 10;
    const int CELL = 48;
    const int BOARD_W = COLS * CELL;
    const int BOARD_H = ROWS * CELL;
    const int BOARD_X = (W - BOARD_W) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD_H) / 2;
    const int MINE_COUNT = 20;
    const float HOLD_FLAG = 0.45f;          // 左键按住超过这么久 = 插旗（移动端没有右键）
                                            // 比 0.35 稍大：让开「抬手后指针状态还保持一小会儿」

    // ==================== 状态 ====================
    struct Cell {
        bool mine = false;        // 是不是雷
        bool open = false;        // 翻开没有
        bool flag = false;        // 插旗没有
        int  around = 0;          // 周围 8 格有几颗雷
    };

    struct Game {
        Cell cell[ROWS][COLS];
        int  opened = 0;          // 已翻开的格子数（用来判断胜利）
        int  flags = 0;
        bool dead = false;
        bool won = false;
        bool firstClick = true;   // 还没点过第一下

        // 鼠标上一帧是否按着（用来做边沿检测）
        bool lastLeft = false;
        bool lastRight = false;

        // 左键长按判定用：按下时记住位置和时间，松开时才知道是「点」还是「按」
        bool  holding = false;
        float holdTime = 0.0f;
        int   holdX = 0, holdY = 0;

        bool inBoard(int x, int y) const {
            return x >= 0 && x < COLS && y >= 0 && y < ROWS;
        }

        void reset() {
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x)
                    cell[y][x] = Cell{};

            opened = 0;
            flags = 0;
            dead = false;
            won = false;
            firstClick = true;
            lastLeft = lastRight = false;
            holding = false;
            holdTime = 0.0f;

            // 随机布雷
            int placed = 0;
            while (placed < MINE_COUNT) {
                const int x = std::rand() % COLS;
                const int y = std::rand() % ROWS;
                if (cell[y][x].mine) continue;
                cell[y][x].mine = true;
                ++placed;
            }

            countAll();
        }

        // 统计每格周围的雷数
        void countAll() {
            for (int y = 0; y < ROWS; ++y) {
                for (int x = 0; x < COLS; ++x) {
                    int n = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            if (dx == 0 && dy == 0) continue;
                            if (inBoard(x + dx, y + dy) && cell[y + dy][x + dx].mine) ++n;
                        }
                    cell[y][x].around = n;
                }
            }
        }

        // 第一次点击保证安全：如果正好点到雷，把它挪到别处重新统计
        void makeSafe(int sx, int sy) {
            if (!cell[sy][sx].mine) return;

            cell[sy][sx].mine = false;
            while (true) {
                const int x = std::rand() % COLS;
                const int y = std::rand() % ROWS;
                if (!cell[y][x].mine) { cell[y][x].mine = true; break; }
            }
            countAll();
        }

        void reveal(int sx, int sy) {
            if (!inBoard(sx, sy) || cell[sy][sx].open || cell[sy][sx].flag) return;

            // 用显式栈替代递归：翻到 0 时把周围压栈，逐个处理
            std::vector<std::pair<int, int>> stack;
            stack.push_back({ sx, sy });

            while (!stack.empty()) {
                const auto p = stack.back();
                stack.pop_back();
                const int x = p.first, y = p.second;

                if (!inBoard(x, y)) continue;
                Cell& c = cell[y][x];
                if (c.open || c.flag) continue;

                c.open = true;
                ++opened;

                if (c.mine) {                 // 踩雷
                    dead = true;
                    return;
                }

                // 周围没有雷，就把 8 个邻居都翻开
                if (c.around == 0) {
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                            if (dx || dy) stack.push_back({ x + dx, y + dy });
                }
            }

            if (opened >= COLS * ROWS - MINE_COUNT) won = true;
        }

        // 把画布坐标换算成格子坐标；不在棋盘里返回 false
        bool pick(int mx, int my, int& gx, int& gy) const {
            if (mx < BOARD_X || my < BOARD_Y) return false;
            gx = (mx - BOARD_X) / CELL;
            gy = (my - BOARD_Y) / CELL;
            return inBoard(gx, gy);
        }

        void update(float dt, const Input& in) {
            if (dead || won) return;

            const bool left = in.mouseDown(0);
            const bool right = in.mouseDown(1);

            // 边沿检测：这一帧按着、上一帧没按，才算"按下了"
            const bool leftPress = left && !lastLeft;
            const bool rightPress = right && !lastRight;
            lastRight = right;

            int gx = 0, gy = 0;
            const bool over = pick(in.mouseX(), in.mouseY(), gx, gy);

            // ---- 右键：立刻插旗 / 取消插旗（桌面端）----
            if (rightPress && over) {
                if (firstClick) { makeSafe(gx, gy); firstClick = false; }
                toggleFlag(gx, gy);
                lastLeft = left;
                return;
            }

            // ---- 左键：先只记下按下的位置和时间，松开时才判定 ----
            if (leftPress) {
                holding = over;
                holdTime = 0.0f;
                holdX = gx;
                holdY = gy;
            }
            else if (left && holding) {
                holdTime += dt;                    // 还按着，继续计时
            }

            if (!left && lastLeft && holding) {    // 这一帧刚松开
                holding = false;
                if (over && gx == holdX && gy == holdY) {
                    if (holdTime >= HOLD_FLAG) {
                        // 按住超过阈值：算插旗（移动端就靠这个）
                        if (firstClick) { makeSafe(gx, gy); firstClick = false; }
                        toggleFlag(gx, gy);
                    }
                    else if (!cell[gy][gx].open && !cell[gy][gx].flag) {
                        if (firstClick) { makeSafe(gx, gy); firstClick = false; }
                        reveal(gx, gy);
                    }
                }
            }

            lastLeft = left;
        }

        // 插旗 / 取消插旗（只对没翻开的格子有效）
        void toggleFlag(int x, int y) {
            if (cell[y][x].open) return;
            cell[y][x].flag = !cell[y][x].flag;
            flags += cell[y][x].flag ? 1 : -1;
        }
    };

    // 数字 1~8 各给一个颜色，越多越"热"
    uint32_t numberColor(int n) {
        switch (n) {
        case 1: return pal::info;
        case 2: return pal::player;
        case 3: return pal::reward;
        case 4: return pal::target;
        case 5: return pal::extra;
        default: return 0xFF94E2D5;
        }
    }

    void draw(Canvas& canvas, const Game& g, int mouseX, int mouseY) {
        canvas.clear(pal::bg);

        int hoverX = -1, hoverY = -1;
        g.pick(mouseX, mouseY, hoverX, hoverY);

        // ---------------- 棋盘 ----------------
        for (int y = 0; y < ROWS; ++y) {
            for (int x = 0; x < COLS; ++x) {
                const Cell& c = g.cell[y][x];
                const float px = (float)(BOARD_X + x * CELL);
                const float py = (float)(BOARD_Y + y * CELL);

                // 底色：未翻开是浮起的灰块，翻开后是下沉的深色
                uint32_t bgColor = c.open ? 0xFF23242F : pal::raised;
                if (!c.open && !g.dead && x == hoverX && y == hoverY)
                    bgColor = 0xFF3D3F55;                 // 悬停高亮
                canvas.rect(px + 1.0f, py + 1.0f, CELL - 2.0f, CELL - 2.0f,
                    Style().fill(bgColor).radius(5));

                if (c.open) {
                    if (c.mine) {
                        canvas.circle(px + CELL * 0.5f, py + CELL * 0.5f, CELL * 0.24f,
                            Style().fill(pal::target));
                    }
                    else if (c.around > 0) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "%d", c.around);
                        canvas.textCentered((int)(px + CELL * 0.5f), (int)(py + CELL * 0.5f),
                            buf, 22, numberColor(c.around), FontStyle::Bold);
                    }
                }
                else if (c.flag) {
                    // 旗子用一个小三角 + 旗杆
                    canvas.line(px + CELL * 0.5f, py + CELL * 0.28f,
                                px + CELL * 0.5f, py + CELL * 0.74f,
                                Style().stroke(pal::dim).width(2));
                    canvas.triangle(px + CELL * 0.5f, py + CELL * 0.28f,
                                    px + CELL * 0.78f, py + CELL * 0.40f,
                                    px + CELL * 0.5f, py + CELL * 0.52f,
                                    Style().fill(pal::reward));
                }
            }
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "扫雷", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "左键翻开 · 右键插旗 · R 重开", 11, pal::dim);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d", MINE_COUNT - g.flags);
        canvas.textCentered(640, 26, buf, 20, pal::target, FontStyle::Bold);
        canvas.textCentered(640, 46, "剩余雷数", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.opened);
        canvas.textCentered(730, 26, buf, 20, pal::text, FontStyle::Bold);
        canvas.textCentered(730, 46, "已翻开", 11, pal::dim);

        // ---------------- 结束 ----------------
        if (g.dead || g.won) {
            canvas.rect((float)W / 2 - 160, (float)H / 2 - 70, 320, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));

            canvas.textCentered(W / 2, H / 2 - 26, g.won ? "全部清理完毕" : "踩到雷了", 28,
                g.won ? pal::player : pal::target, FontStyle::Bold);
            canvas.textCentered(W / 2, H / 2 + 40, "按 R 重开", 14, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Minesweeper · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x52)) g.reset();     // R
        g.update(loop.delta(), in);

        draw(canvas, g, in.mouseX(), in.mouseY());
        loop.present(canvas);
    }
    return 0;
}
