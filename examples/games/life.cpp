// PA2D 示例：生命游戏（Conway's Game of Life）
//
// 规则只有三条：
//     有 3 个邻居的格子出生；有 2~3 个邻居的活格子存活；其余都死亡。
//
// 这个示例想讲两件事：
//     1. 「双缓冲」——算出下一帧的所有格子之后再整体替换。
//        如果边算边写，先改的格子会影响后算的格子，结果就不对了。
//     2. 状态和界面分开：一格数据就是一个 age，颜色由 age 决定。
//
// 按键：空格 暂停 / 继续    R 随机    C 清空    方向键 单步（暂停时）

#include <pa2d.h>

#include "palette.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ---------------- 场地 ----------------
    const int W = 800, H = 600;
    const int HEADER = pal::headerHeight;
    const int CELL = 10;                     // 格子边长
    const int COLS = W / CELL;               // 80
    const int ROWS = (H - HEADER) / CELL;    // 54

    // ---------------- 状态 ----------------
    // 每个格子存一个整数：
    //     0    = 死
    //     1~N  = 活了多少帧（用来让新生的格子亮一点，产生"扩散感"）
    using Grid = std::vector<unsigned char>;

    struct World {
        Grid cells = Grid((size_t)COLS * ROWS, 0);
        int  generation = 0;
        bool paused = false;

        unsigned char& at(int x, int y) { return cells[(size_t)y * COLS + x]; }
        unsigned char  at(int x, int y) const { return cells[(size_t)y * COLS + x]; }

        // 四周环绕：从右边缘走出去就从左边回来，这样图案不会在边界死掉
        unsigned char neighbor(int x, int y) const {
            return at((x + COLS) % COLS, (y + ROWS) % ROWS);
        }

        void randomize() {
            for (auto& c : cells) c = (std::rand() % 100 < 28) ? 1 : 0;
            generation = 0;
        }

        void clear() {
            for (auto& c : cells) c = 0;
            generation = 0;
        }

        // 推进一帧
        void step() {
            Grid next = cells;                   // 先复制一份再改 —— 这就是双缓冲

            for (int y = 0; y < ROWS; ++y) {
                for (int x = 0; x < COLS; ++x) {
                    int alive = 0;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            if (dx == 0 && dy == 0) continue;
                            if (neighbor(x + dx, y + dy)) ++alive;
                        }

                    const unsigned char me = at(x, y);
                    unsigned char& out = next[(size_t)y * COLS + x];

                    if (me) {
                        out = (alive == 2 || alive == 3) ? (unsigned char)(me > 200 ? me : me + 1) : 0;
                    }
                    else {
                        out = (alive == 3) ? 1 : 0;   // 新生：age 从 1 开始
                    }
                }
            }

            cells.swap(next);                    // 整体替换
            ++generation;
        }

        int population() const {
            int n = 0;
            for (auto c : cells) if (c) ++n;
            return n;
        }
    };

    // 活的越久越暗，新生的最亮 —— 不用画动画也能看出图案在扩散
    uint32_t cellColor(unsigned char age) {
        if (age == 0) return pal::bg;
        if (age == 1) return pal::playerLit;     // 刚出生
        if (age <= 3) return pal::player;        // 青壮年
        return 0xFF7FB77A;                       // 已经稳定的老细胞
    }

    void draw(Canvas& canvas, const World& w) {
        canvas.clear(pal::bg);

        // 场地里每个活格子画一个方块
        for (int y = 0; y < ROWS; ++y) {
            for (int x = 0; x < COLS; ++x) {
                const unsigned char age = w.at(x, y);
                if (!age) continue;
                canvas.rect((float)(x * CELL) + 1.0f, (float)(HEADER + y * CELL) + 1.0f,
                    CELL - 2.0f, CELL - 2.0f,
                    Style().fill(cellColor(age)).radius(2));
            }
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)HEADER, Style().fill(pal::surface));
        canvas.text(20, 14, "生命游戏", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "B3/S23", 11, pal::dim);

        char buf[64];
        std::snprintf(buf, sizeof(buf), "%d", w.generation);
        canvas.textCentered(600, 26, buf, 20, pal::info, FontStyle::Bold);
        canvas.textCentered(600, 46, "代", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", w.population());
        canvas.textCentered(700, 26, buf, 20, pal::text, FontStyle::Bold);
        canvas.textCentered(700, 46, "存活", 11, pal::dim);

        // ---------------- 提示 ----------------
        // 提示压在细胞上会看不清，先垫一条底衬
        canvas.rect((float)W / 2 - 190, (float)H - 40, 380, 28,
            Style().fill(0xD9181825).radius(8));
        if (w.paused) {
            canvas.textCentered(W / 2, H - 26, "暂停中 · 空格继续 · 方向键单步", 13, pal::text);
        }
        else {
            canvas.textCentered(W / 2, H - 26, "空格 暂停    R 随机    C 清空", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Life · PA2D");
    Canvas canvas(W, H, pal::bg);

    World w;
    w.randomize();

    float wait = 0.0f;
    const float interval = 0.09f;            // 每帧间隔（秒）

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        // ---------------- 输入 ----------------
        if (in.keyPressed(0x20)) w.paused = !w.paused;      // 空格
        if (in.keyPressed(0x52)) w.randomize();             // R
        if (in.keyPressed(0x43)) w.clear();                 // C
        if (in.keyPressed(0x27)) w.step();                  // → 单步

        // ---------------- 逻辑 ----------------
        if (!w.paused) {
            wait += dt;
            while (wait >= interval) {
                wait -= interval;
                w.step();
            }
        }

        draw(canvas, w);
        loop.present(canvas);
    }
    return 0;
}