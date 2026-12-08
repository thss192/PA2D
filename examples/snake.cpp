// PA2D 示例：贪吃蛇 —— 用 Loop 写的网格游戏
//
// 方向键或 WASD 控制，吃到一个食物长一节、加 10 分，速度也会加快一点。
// 撞墙或撞到自己就结束，按空格重开。桌面端和 Web 端跑的是同一份代码。
//
// 顺带演示几件事：
//   - 用 Loop::delta() 做「固定步长」的网格推进，帧率高低不影响游戏速度
//   - 每帧只清屏重画，不做局部更新 —— 简单直接，也方便看清绘制顺序
//   - 圆角矩形、圆、文字 HUD 的组合

#include <pa2d.h>

#include <algorithm>
#include <cstdio>
#include <deque>
#include <utility>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int   W = 800, H = 600;
    const int   HEADER = 56;                     // 顶部信息栏高度
    const int   CELL = 32;                       // 格子边长
    const int   COLS = W / CELL;                 // 25
    const int   ROWS = (H - HEADER) / CELL;      // 17

    // ==================== 手感参数 ====================
    const float TICK_0 = 0.175f;                 // 初始每拍间隔（秒）
    const float TICK_MIN = 0.070f;               // 最快时的间隔
    const float TICK_STEP = 0.004f;              // 每吃一个加快多少
    const int   SCORE_PER_FOOD = 10;
    const int   START_LEN = 3;

    // ==================== 配色 ====================
    const unsigned int C_BG = 0xFF0B0C10;
    const unsigned int C_GRID = 0xFF141A22;
    const unsigned int C_HEAD = 0xFF6EE7F9;
    const unsigned int C_BODY = 0xFF22B8CF;
    const unsigned int C_TAIL = 0xFF0E7490;
    const unsigned int C_FOOD = 0xFFFBBF24;
    const unsigned int C_TEXT = 0xFFE5E7EB;
    const unsigned int C_DIM = 0xFF6B7280;

    using Cell = std::pair<int, int>;            // (列, 行)

    struct Game {
        std::deque<Cell> body;                   // 头在前
        int  dx = 1, dy = 0;                     // 当前方向
        int  ndx = 1, ndy = 0;                   // 缓冲方向：下一拍才生效
        Cell food{ 0, 0 };
        int  score = 0, best = 0;
        int  grow = 0;                           // 待生长的节数
        bool dead = false;
        float acc = 0.0f;                        // 距离下一拍的累计时间
        float tick = TICK_0;
        float time = 0.0f;                       // 总时长，用于食物脉动

        // 重置到初始状态：长度 3、朝右、居中
        void reset() {
            body.clear();
            const int cx = COLS / 2, cy = ROWS / 2;
            for (int i = 0; i < START_LEN; ++i) body.push_back({ cx - i, cy });
            dx = ndx = 1;
            dy = ndy = 0;
            grow = 0;
            dead = false;
            acc = 0;
            tick = TICK_0;
            if (score > best) best = score;
            score = 0;
            placeFood();
        }

        bool occupied(int x, int y) const {
            return std::any_of(body.begin(), body.end(),
                               [&](const Cell& c) { return c.first == x && c.second == y; });
        }

        // 在所有空格子里随机挑一个放食物；棋盘被填满时返回 false
        bool placeFood() {
            std::vector<Cell> free;
            free.reserve(COLS * ROWS - static_cast<int>(body.size()));
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x)
                    if (!occupied(x, y)) free.push_back({ x, y });
            if (free.empty()) return false;
            food = free[static_cast<size_t>(std::rand()) % free.size()];
            return true;
        }

        // 推进一拍。返回 true 表示这一步吃到了食物。
        bool step() {
            dx = ndx;
            dy = ndy;

            Cell head = body.front();
            head.first += dx;
            head.second += dy;

            // 撞墙
            if (head.first < 0 || head.first >= COLS || head.second < 0 || head.second >= ROWS) {
                dead = true;
                return false;
            }
            // 撞自己：尾巴这一步会让开，除非正在生长
            if (grow == 0) {
                const Cell& tail = body.back();
                if (head == tail) {
                    // 尾巴马上要离开，这一格是安全的
                }
                else if (occupied(head.first, head.second)) {
                    dead = true;
                    return false;
                }
            }
            else if (occupied(head.first, head.second)) {
                dead = true;
                return false;
            }

            body.push_front(head);

            const bool ate = (head == food);
            if (ate) {
                score += SCORE_PER_FOOD;
                grow += 1;
                tick = std::max(TICK_MIN, tick - TICK_STEP);
                if (!placeFood()) {                  // 填满了，当作通关
                    dead = true;
                }
            }
            else if (grow > 0) {
                grow -= 1;                           // 用掉一次生长，不切尾巴
            }
            else {
                body.pop_back();                     // 正常前进：尾巴跟上来
            }
            return ate;
        }
    };

    // 某个格子左上角的像素坐标
    inline float cellX(int col) { return static_cast<float>(col * CELL); }
    inline float cellY(int row) { return static_cast<float>(HEADER + row * CELL); }

    // 蛇身颜色：越靠尾巴越暗，形成一点渐变
    unsigned int bodyColor(size_t index, size_t total) {
        const float t = total > 1 ? static_cast<float>(index) / static_cast<float>(total - 1) : 0.0f;
        const unsigned int a = (C_BODY >> 16) & 0xFF, b = (C_TAIL >> 16) & 0xFF;
        const unsigned int ag = (C_BODY >> 8) & 0xFF, bg = (C_TAIL >> 8) & 0xFF;
        const unsigned int ab = C_BODY & 0xFF, bb = C_TAIL & 0xFF;
        const unsigned int r = static_cast<unsigned int>(a + (b - a) * t);
        const unsigned int g = static_cast<unsigned int>(ag + (bg - ag) * t);
        const unsigned int bl = static_cast<unsigned int>(ab + (bb - ab) * t);
        return 0xFF000000u | (r << 16) | (g << 8) | bl;
    }

} // namespace

int main() {
    Loop loop(W, H, "Snake · PA2D");
    Canvas canvas(W, H, C_BG);

    Game g;
    g.reset();

    char buf[128];

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();
        g.time += dt;

        // ---------------- 输入 ----------------
        // 只缓冲方向，真正生效是在下一拍；并且不许直接掉头
        auto turn = [&](int nx, int ny) {
            if (nx == -g.dx && ny == -g.dy) return;      // 反方向无效
            if (nx == g.dx && ny == g.dy) return;        // 同一个方向也不用改
            g.ndx = nx;
            g.ndy = ny;
        };
        if (in.keyPressed(0x26) || in.keyPressed(0x57)) turn(0, -1);   // ↑ / W
        if (in.keyPressed(0x28) || in.keyPressed(0x53)) turn(0, 1);    // ↓ / S
        if (in.keyPressed(0x25) || in.keyPressed(0x41)) turn(-1, 0);   // ← / A
        if (in.keyPressed(0x27) || in.keyPressed(0x44)) turn(1, 0);    // → / D

        if (g.dead && in.keyPressed(0x20)) g.reset();                  // 空格重开

        // ---------------- 逻辑 ----------------
        if (!g.dead) {
            g.acc += dt;
            // 固定步长：不管帧率多少，每一拍的间隔都由 tick 决定
            while (g.acc >= g.tick && !g.dead) {
                g.acc -= g.tick;
                g.step();
            }
        }
        else if (g.score > g.best) {
            g.best = g.score;
        }

        // ---------------- 绘制 ----------------
        canvas.clear(C_BG);

        // 网格
        for (int x = 0; x <= COLS; ++x)
            canvas.line(cellX(x), static_cast<float>(HEADER), cellX(x), static_cast<float>(H),
                Style().stroke(C_GRID).width(1));
        for (int y = 0; y <= ROWS; ++y)
            canvas.line(0.0f, cellY(y), static_cast<float>(W), cellY(y),
                Style().stroke(C_GRID).width(1));

        // 场地边框
        canvas.rect(0.0f, static_cast<float>(HEADER), static_cast<float>(W),
            static_cast<float>(H - HEADER), Style().stroke(0xFF1F2937).width(2));

        // 食物：脉动的圆
        {
            const float pulse = 0.5f + 0.5f * std::sin(g.time * 6.0f);
            const float r = CELL * (0.26f + 0.06f * pulse);
            const float fx = cellX(g.food.first) + CELL * 0.5f;
            const float fy = cellY(g.food.second) + CELL * 0.5f;
            canvas.circle(fx, fy, r + 3.0f * pulse, Style().fill(0x22FFD166));   // 外发光
            canvas.circle(fx, fy, r, Style().fill(C_FOOD));
        }

        // 蛇身：从头到尾逐节变暗
        const size_t n = g.body.size();
        for (size_t i = n; i-- > 0;) {
            const Cell& c = g.body[i];
            const float pad = 1.5f;
            const unsigned int col = (i == 0) ? C_HEAD : bodyColor(i, n);
            canvas.rect(cellX(c.first) + pad, cellY(c.second) + pad,
                CELL - pad * 2, CELL - pad * 2,
                Style().fill(col).radius(i == 0 ? 9.0f : 7.0f));
        }

        // 蛇头眼睛：朝当前方向偏一点
        if (!g.body.empty()) {
            const Cell& h = g.body.front();
            const float cx = cellX(h.first) + CELL * 0.5f;
            const float cy = cellY(h.second) + CELL * 0.5f;
            const float off = CELL * 0.17f;
            const float er = CELL * 0.10f;
            const float ex = static_cast<float>(g.dx) * off;
            const float ey = static_cast<float>(g.dy) * off;
            // 眼睛分列在前进方向的左右两侧
            const float px = -static_cast<float>(g.dy) * off;
            const float py = static_cast<float>(g.dx) * off;
            canvas.circle(cx + ex + px, cy + ey + py, er, Style().fill(0xFF0B0C10));
            canvas.circle(cx + ex - px, cy + ey - py, er, Style().fill(0xFF0B0C10));
        }

        // ---------------- HUD ----------------
        canvas.rect(0.0f, 0.0f, static_cast<float>(W), static_cast<float>(HEADER),
            Style().fill(0xFF0F1318));
        canvas.line(0.0f, static_cast<float>(HEADER), static_cast<float>(W),
            static_cast<float>(HEADER), Style().stroke(0xFF1F2937).width(2));

        canvas.text(18.0f, 16.0f, "贪吃蛇 Snake", 20, C_TEXT, FontStyle::Bold);

        std::snprintf(buf, sizeof(buf), "分数 %d", g.score);
        canvas.text(240.0f, 20.0f, buf, 17, C_HEAD, FontStyle::Bold);

        std::snprintf(buf, sizeof(buf), "最高 %d", std::max(g.best, g.score));
        canvas.text(360.0f, 20.0f, buf, 15, C_DIM);

        std::snprintf(buf, sizeof(buf), "长度 %d", static_cast<int>(g.body.size()));
        canvas.text(486.0f, 20.0f, buf, 15, C_DIM);

        std::snprintf(buf, sizeof(buf), "节奏 %.0f ms", g.tick * 1000.0f);
        canvas.text(610.0f, 20.0f, buf, 15, C_DIM);

        // ---------------- 结束覆盖层 ----------------
        if (g.dead) {
            canvas.rect(static_cast<float>(W) * 0.5f - 200, static_cast<float>(H) * 0.5f - 84,
                400, 168,
                Style().fill(0xE60B0C10).radius(18).stroke(0xFF2A3038).width(2));

            const bool full = (g.body.size() >= static_cast<size_t>(COLS * ROWS));
            canvas.textCentered(static_cast<float>(W) * 0.5f, static_cast<float>(H) * 0.5f - 42,
                full ? "全部填满！" : "游戏结束", 34, full ? C_FOOD : C_HEAD, FontStyle::Bold);

            std::snprintf(buf, sizeof(buf), "本局 %d 分 · 长度 %d", g.score,
                static_cast<int>(g.body.size()));
            canvas.textCentered(static_cast<float>(W) * 0.5f, static_cast<float>(H) * 0.5f + 4,
                buf, 18, C_TEXT);

            canvas.textCentered(static_cast<float>(W) * 0.5f, static_cast<float>(H) * 0.5f + 42,
                "按空格重开", 16, C_DIM);
        }
        else if (g.time < 6.0f) {
            // 开局提示，几秒后自动消失
            canvas.textCentered(static_cast<float>(W) * 0.5f, static_cast<float>(H) - 28,
                "方向键 / WASD 控制方向", 15, C_DIM);
        }

        loop.present(canvas);
    }
    return 0;
}