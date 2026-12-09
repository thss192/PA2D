// PA2D 示例：记忆翻牌
//
// 玩法：点开两张牌，图案一样就配对成功；不一样会在一小段时间后翻回去。
//       全部配对完就赢。
//
// 这个示例想讲一件事：**用状态机管"翻到第几张了"**。
//
//     这类交互最容易写成一堆散落的 bool：正在翻、翻了一张、翻了两张、在等待……
//     一旦漏掉某个组合，就会出现"连点三张"之类的怪现象。
//     这里用一个明确的枚举 + 一个倒计时，规则只有三条，不会乱：
//
//         Idle      —— 没有牌是正面朝上的
//         OneOpen   —— 开了一张，等第二张
//         Checking  —— 开了两张，倒计时结束后判定
//
// 另外每对牌用不同的图元（圆、三角、扇形、多边形……），顺便演示了
// 基础图形都能怎么组合出"一眼能区分"的图案。

#include <pa2d.h>

#include "palette.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;
    const int N = 4;                         // 4x4 = 16 张 = 8 对
    const int PAIRS = N * N / 2;
    const int CELL = 116;
    const int GAP = 8;
    const int BOARD = N * CELL;
    const int BOARD_X = (W - BOARD) / 2;
    const int BOARD_Y = pal::headerHeight + (H - pal::headerHeight - BOARD) / 2;

    const float FLIP_BACK_DELAY = 0.75f;     // 配错了，停多久再翻回去

    // ==================== 状态 ====================
    struct Card {
        int  pairId = 0;                     // 0..PAIRS-1，相同的两张是一个 pairId
        bool open = false;                   // 正面朝上
        bool matched = false;                // 已经配对成功（永久正面）
    };

    enum class Phase { Idle, OneOpen, Checking };

    struct Game {
        Card card[N][N];
        Phase phase = Phase::Idle;
        int  firstX = 0, firstY = 0;         // OneOpen / Checking 时记住第一张
        int  secondX = 0, secondY = 0;
        float checkTimer = 0.0f;
        int  moves = 0;
        int  matched = 0;
        bool won = false;
        bool lastLeft = false;

        void reset() {
            // 造 8 对牌，然后洗牌（记忆游戏可以随便洗，不存在无解问题）
            std::vector<int> ids;
            for (int i = 0; i < PAIRS; ++i) { ids.push_back(i); ids.push_back(i); }
            for (int i = (int)ids.size() - 1; i > 0; --i)
                std::swap(ids[i], ids[std::rand() % (i + 1)]);

            int k = 0;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    card[y][x] = Card{};
                    card[y][x].pairId = ids[k++];
                }

            phase = Phase::Idle;
            checkTimer = 0.0f;
            moves = 0;
            matched = 0;
            won = false;
            lastLeft = false;
        }

        void openCard(int x, int y) {
            Card& c = card[y][x];
            if (c.open || c.matched) return;

            c.open = true;
            ++moves;

            if (phase == Phase::Idle) {
                phase = Phase::OneOpen;
                firstX = x;
                firstY = y;
            }
            else if (phase == Phase::OneOpen) {
                secondX = x;
                secondY = y;
                phase = Phase::Checking;
                checkTimer = FLIP_BACK_DELAY;
            }
            // Checking 阶段点击一律忽略 —— 这条规则就是靠状态机保证的
        }

        void update(float dt, const Input& in) {
            // ---- 倒计时结束后判定 ----
            if (phase == Phase::Checking) {
                checkTimer -= dt;
                if (checkTimer <= 0.0f) {
                    Card& a = card[firstY][firstX];
                    Card& b = card[secondY][secondX];

                    if (a.pairId == b.pairId) {
                        a.matched = b.matched = true;
                        ++matched;
                        if (matched == PAIRS) won = true;
                    }
                    else {
                        a.open = false;
                        b.open = false;
                    }
                    phase = Phase::Idle;
                }
                return;                          // 判定期间不接受新点击
            }

            // ---- 鼠标 ----
            const bool left = in.mouseDown(0);
            const bool click = left && !lastLeft;
            lastLeft = left;

            if (!click || won) return;

            const int mx = in.mouseX(), my = in.mouseY();
            if (mx < BOARD_X || my < BOARD_Y ||
                mx >= BOARD_X + BOARD || my >= BOARD_Y + BOARD) return;

            openCard((mx - BOARD_X) / CELL, (my - BOARD_Y) / CELL);
        }
    };

    // 8 对牌各自的图案：用不同图元，远看也能分出来
    void drawGlyph(Canvas& canvas, int pairId, float cx, float cy, float r) {
        const uint32_t colors[PAIRS] = {
            pal::player, pal::target, pal::info, pal::reward,
            pal::extra, 0xFF94E2D5, 0xFF89DCEB, 0xFFF5C2E7
        };
        const uint32_t c = colors[pairId % PAIRS];

        switch (pairId) {
        case 0:   // 实心圆
            canvas.circle(cx, cy, r * 0.72f, Style().fill(c));
            break;
        case 1:   // 圆环
            canvas.circle(cx, cy, r * 0.66f, Style().stroke(c).width(7));
            break;
        case 2:   // 三角
            canvas.triangle(cx, cy - r * 0.72f, cx - r * 0.72f, cy + r * 0.6f,
                            cx + r * 0.72f, cy + r * 0.6f, Style().fill(c));
            break;
        case 3:   // 方块
            canvas.rect(cx - r * 0.62f, cy - r * 0.62f, r * 1.24f, r * 1.24f,
                Style().fill(c).radius(6));
            break;
        case 4:   // 菱形
            canvas.polygon({ {cx, cy - r * 0.8f}, {cx + r * 0.7f, cy},
                             {cx, cy + r * 0.8f}, {cx - r * 0.7f, cy} },
                Style().fill(c));
            break;
        case 5:   // 四分之一扇形
            canvas.sector(cx - r * 0.4f, cy + r * 0.4f, r * 1.1f, 180.0f, 270.0f,
                Style().fill(c));
            break;
        case 6:   // 五角星
            {
                std::vector<Point> star;
                for (int i = 0; i < 5; ++i) {
                    const float a1 = -1.5708f + i * 1.2566f;
                    star.push_back({ cx + r * 0.8f * std::cos(a1), cy + r * 0.8f * std::sin(a1) });
                    const float a2 = a1 + 0.6283f;
                    star.push_back({ cx + r * 0.34f * std::cos(a2), cy + r * 0.34f * std::sin(a2) });
                }
                canvas.polygon(star, Style().fill(c));
            }
            break;
        default:  // 7：两条横杠
            canvas.rect(cx - r * 0.7f, cy - r * 0.42f, r * 1.4f, r * 0.26f,
                Style().fill(c).radius(4));
            canvas.rect(cx - r * 0.7f, cy + r * 0.16f, r * 1.4f, r * 0.26f,
                Style().fill(c).radius(4));
            break;
        }
    }

    void draw(Canvas& canvas, const Game& g, int mouseX, int mouseY) {
        canvas.clear(pal::bg);

        canvas.rect((float)BOARD_X - 8, (float)BOARD_Y - 8,
            (float)BOARD + 16, (float)BOARD + 16,
            Style().fill(pal::surface).radius(14));

        int hoverX = -1, hoverY = -1;
        if (mouseX >= BOARD_X && mouseY >= BOARD_Y) {
            const int gx = (mouseX - BOARD_X) / CELL;
            const int gy = (mouseY - BOARD_Y) / CELL;
            if (gx >= 0 && gx < N && gy >= 0 && gy < N) { hoverX = gx; hoverY = gy; }
        }

        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                const Card& c = g.card[y][x];
                const float px = (float)(BOARD_X + x * CELL);
                const float py = (float)(BOARD_Y + y * CELL);
                const float cx = px + CELL * 0.5f;
                const float cy = py + CELL * 0.5f;

                if (c.open || c.matched) {
                    // 正面：浅底 + 图案
                    const uint32_t face = c.matched ? 0xFF2A3344 : pal::raised;
                    canvas.rect(px + GAP * 0.5f, py + GAP * 0.5f, CELL - GAP, CELL - GAP,
                        Style().fill(face).radius(10));
                    drawGlyph(canvas, c.pairId, cx, cy, CELL * 0.36f);
                }
                else {
                    // 背面：深色块 + 中间一个问号点
                    const bool hover = (x == hoverX && y == hoverY);
                    canvas.rect(px + GAP * 0.5f, py + GAP * 0.5f, CELL - GAP, CELL - GAP,
                        Style().fill(hover ? 0xFF3D3F55 : 0xFF2A2B3C).radius(10));
                    canvas.circle(cx, cy, CELL * 0.10f,
                        Style().fill(hover ? pal::dim : 0xFF3D3F55));
                }
            }
        }

        // ---------------- 顶栏 ----------------
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "记忆翻牌", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "点开两张一样的图案", 11, pal::dim);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d / %d", g.matched, PAIRS);
        canvas.textCentered(660, 26, buf, 20, pal::player, FontStyle::Bold);
        canvas.textCentered(660, 46, "已配对", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.moves);
        canvas.textCentered(740, 26, buf, 20, pal::text, FontStyle::Bold);
        canvas.textCentered(740, 46, "翻牌次数", 11, pal::dim);

        // ---------------- 胜利 ----------------
        if (g.won) {
            canvas.rect((float)BOARD_X, (float)(BOARD_Y + BOARD / 2 - 70),
                (float)BOARD, 140,
                Style().fill(0xE6181825).radius(14).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 - 22, "全部配对", 30, pal::player, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "共翻了 %d 次", g.moves);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 16, buf, 16, pal::text);
            canvas.textCentered(W / 2, BOARD_Y + BOARD / 2 + 46, "按 R 再来一局", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Memory · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(31337);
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