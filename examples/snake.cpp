// PA2D 示例：贪吃蛇
//
// 玩法：方向键或 WASD 转向，吃到食物加 10 分并变长，撞墙或撞到自己结束。
//       空格重开，P 暂停。
//
// 这份示例有意写得直白，方便对照学习。阅读顺序：
//       1. 场地与配色 —— 所有常量集中放在最前面，改手感只需要动这里
//       2. 游戏状态   —— 蛇、方向、食物、分数，都是最朴素的类型
//       3. 规则       —— reset / step / placeFood，不涉及任何绘制
//       4. 绘制       —— 只读状态不修改，一个函数画完一帧
//       5. 主循环     —— 收输入 → 推进逻辑 → 绘制 → 上屏
//
// Loop 是跨平台的：桌面端起一个窗口，Web 端就是页面画布，同一份代码。

#include <pa2d.h>

#include <algorithm>
#include <cstdio>
#include <deque>
#include <utility>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 1. 场地与配色 ====================

    const int W = 800;                    // 窗口宽
    const int H = 600;                    // 窗口高
    const int HEADER = 56;                // 顶部信息栏高度
    const int CELL = 32;                  // 每个格子的边长
    const int COLS = W / CELL;            // 横向格子数 = 25
    const int ROWS = (H - HEADER) / CELL; // 纵向格子数 = 17

    // 手感参数：想让游戏更难或更简单，改这四个数就够了
    const float TICK_START = 0.175f;      // 开局每走一格的间隔（秒）
    const float TICK_FASTEST = 0.070f;    // 最快时的间隔
    const float TICK_EACH_FOOD = 0.004f;  // 每吃一个加快多少
    const int   SCORE_EACH_FOOD = 10;     // 每吃一个加多少分

    // 配色取自 Catppuccin Mocha。
    // 三条规矩：绿色只代表"你"，粉色只代表"目标"，灰色只代表"信息"。
    const unsigned int COL_BG = 0xFF1E1E2E;      // 场地底色
    const unsigned int COL_HEADER = 0xFF181825;  // 顶部信息栏
    const unsigned int COL_GRID = 0xFF2A2B3C;    // 网格线（只比底色亮一档，不抢视线）
    const unsigned int COL_SNAKE = 0xFFA6E3A1;   // 蛇身
    const unsigned int COL_HEAD = 0xFFC9F0C4;    // 蛇头（比身子亮一档）
    const unsigned int COL_FOOD = 0xFFF38BA8;    // 食物（画面里唯一的暖色）
    const unsigned int COL_TEXT = 0xFFCDD6F4;    // 主文字
    const unsigned int COL_DIM = 0xFF6C7086;     // 次要文字
    const unsigned int COL_DEAD = 0xFFF38BA8;    // 死亡时的蛇

    // ==================== 2. 游戏状态 ====================

    using Cell = std::pair<int, int>;     // 一个格子：(列, 行)

    struct Game {
        std::deque<Cell> snake;           // 蛇身，第 0 个是头
        int  dx = 1, dy = 0;              // 当前方向
        int  nextDx = 1, nextDy = 0;      // 缓冲方向，下一拍才生效
        Cell food{ 0, 0 };
        int  score = 0;
        int  best = 0;
        float tick = TICK_START;          // 当前每格的间隔
        float wait = 0.0f;                // 距离下一拍还差多少秒
        bool dead = false;
        bool paused = false;

        void reset() {
            best = std::max(best, score);
            score = 0;
            tick = TICK_START;
            wait = 0.0f;
            dead = false;
            paused = false;
            dx = nextDx = 1;
            dy = nextDy = 0;

            // 开局：长度 3，横在场地中间，朝右
            snake.clear();
            const int cx = COLS / 2, cy = ROWS / 2;
            for (int i = 0; i < 3; ++i) snake.push_back({ cx - i, cy });

            placeFood();
        }

        // 这一个格子在不在蛇身上
        bool onSnake(int x, int y) const {
            for (const Cell& c : snake)
                if (c.first == x && c.second == y) return true;
            return false;
        }

        // 把所有空格子收集起来，随机挑一个放食物
        void placeFood() {
            std::vector<Cell> free;
            for (int y = 0; y < ROWS; ++y)
                for (int x = 0; x < COLS; ++x)
                    if (!onSnake(x, y)) free.push_back({ x, y });
            if (!free.empty()) food = free[std::rand() % free.size()];
        }

        // 前进一格。吃到食物时返回 true。
        void step() {
            dx = nextDx;
            dy = nextDy;

            Cell head = snake.front();
            head.first += dx;
            head.second += dy;

            // 撞墙
            if (head.first < 0 || head.first >= COLS ||
                head.second < 0 || head.second >= ROWS) {
                dead = true;
                return;
            }

            const bool ate = (head == food);

            // 撞自己。注意：不吃食物时，尾巴这一拍会离开，
            // 所以新头正好落在「尾巴那一格」是安全的。
            const bool intoTail = (!ate && head == snake.back());
            if (onSnake(head.first, head.second) && !intoTail) {
                dead = true;
                return;
            }

            snake.push_front(head);

            if (!ate) {
                snake.pop_back();          // 没吃到：头进、尾出，长度不变
                return;                    // 吃到了：只进不出，长度 +1
            }

            score += SCORE_EACH_FOOD;
            tick = std::max(TICK_FASTEST, tick - TICK_EACH_FOOD);
            placeFood();
        }
    };

    // ==================== 3. 绘制 ====================

    // 格子左上角在画布上的像素坐标
    int cellX(int col) { return col * CELL; }
    int cellY(int row) { return HEADER + row * CELL; }

    // 顶栏的一列数据：数字在上，标题在下
    void drawStat(Canvas& canvas, int centerX, const char* value, const char* label,
                  unsigned int valueColor) {
        canvas.textCentered(centerX, 26, value, 20, valueColor, FontStyle::Bold);
        canvas.textCentered(centerX, 46, label, 11, COL_DIM);
    }

    void draw(Canvas& canvas, const Game& g, float time) {
        canvas.clear(COL_BG);

        // --- 网格：只用来对位，压到几乎看不见 ---
        for (int c = 1; c < COLS; ++c)
            canvas.line((float)cellX(c), (float)HEADER, (float)cellX(c), (float)H,
                Style().stroke(COL_GRID).width(1));
        for (int r = 1; r < ROWS; ++r)
            canvas.line(0.0f, (float)cellY(r), (float)W, (float)cellY(r),
                Style().stroke(COL_GRID).width(1));

        // --- 食物：外圈淡色底盘 + 内圈实心，轻微呼吸 ---
        {
            const float fx = (float)cellX(g.food.first) + CELL * 0.5f;
            const float fy = (float)cellY(g.food.second) + CELL * 0.5f;
            const float pulse = 1.0f + 0.06f * std::sin(time * 5.0f);
            canvas.circle(fx, fy, CELL * 0.42f * pulse,
                Style().fill((COL_FOOD & 0x00FFFFFF) | 0x3C000000));
            canvas.circle(fx, fy, CELL * 0.30f * pulse, Style().fill(COL_FOOD));
        }

        // --- 蛇 ---
        // 画法：把相邻两节的中心用粗线连起来，再在每节中心补一个圆点收口。
        // 这样得到的是一条连续的蛇，而不是一串独立的方块。
        const unsigned int bodyColor = g.dead ? COL_DEAD : COL_SNAKE;
        const unsigned int headColor = g.dead ? COL_DEAD : COL_HEAD;
        const float bodyWidth = CELL - 6.0f;

        for (size_t i = 0; i + 1 < g.snake.size(); ++i) {
            const Cell& a = g.snake[i];
            const Cell& b = g.snake[i + 1];
            canvas.line((float)cellX(a.first) + CELL * 0.5f, (float)cellY(a.second) + CELL * 0.5f,
                        (float)cellX(b.first) + CELL * 0.5f, (float)cellY(b.second) + CELL * 0.5f,
                        Style().stroke(bodyColor).width(bodyWidth));
        }
        for (size_t i = 0; i + 1 < g.snake.size(); ++i) {     // 关节点，让拐角变圆
            const Cell& c = g.snake[i];
            canvas.circle((float)cellX(c.first) + CELL * 0.5f, (float)cellY(c.second) + CELL * 0.5f,
                bodyWidth * 0.5f, Style().fill(bodyColor));
        }

        // 蛇头：比身子略大、亮一档，再点上两只眼睛
        if (!g.snake.empty()) {
            const Cell& h = g.snake.front();
            const float hx = (float)cellX(h.first) + CELL * 0.5f;
            const float hy = (float)cellY(h.second) + CELL * 0.5f;
            canvas.circle(hx, hy, bodyWidth * 0.62f, Style().fill(headColor));

            // 眼睛沿前进方向偏一点，左右各一只；
            // (dx,dy) 是朝向，(-dy,dx) 正好是它的垂直方向。
            const float fx = (float)g.dx * 4.0f;
            const float fy = (float)g.dy * 4.0f;
            const float sx = (float)(-g.dy) * 5.0f;
            const float sy = (float)(g.dx) * 5.0f;
            canvas.circle(hx + fx + sx, hy + fy + sy, 2.6f, Style().fill(COL_HEADER));
            canvas.circle(hx + fx - sx, hy + fy - sy, 2.6f, Style().fill(COL_HEADER));
        }

        // --- 顶栏 ---
        canvas.rect(0.0f, 0.0f, (float)W, (float)HEADER, Style().fill(COL_HEADER));
        canvas.text(20, 14, "贪吃蛇", 19, COL_TEXT, FontStyle::Bold);

        char buf[64];
        std::snprintf(buf, sizeof(buf), "%d ms/格", (int)(g.tick * 1000.0f));
        canvas.text(20, 38, buf, 11, COL_DIM);

        std::snprintf(buf, sizeof(buf), "%d", g.score);
        drawStat(canvas, 596, buf, "分数", COL_HEAD);

        std::snprintf(buf, sizeof(buf), "%d", std::max(g.best, g.score));
        drawStat(canvas, 682, buf, "最高", COL_TEXT);

        std::snprintf(buf, sizeof(buf), "%d", (int)g.snake.size());
        drawStat(canvas, 762, buf, "长度", COL_TEXT);

        // --- 暂停 / 结束 ---
        if (g.paused) {
            canvas.textCentered(W / 2, H / 2, "暂停", 40, COL_TEXT, FontStyle::Bold);
            canvas.textCentered(W / 2, H / 2 + 40, "按 P 继续", 16, COL_DIM);
        }
        else if (g.dead) {
            canvas.rect((float)W / 2 - 190, (float)H / 2 - 78, 380, 156,
                Style().fill(0xE6181825).radius(18).stroke(COL_GRID).width(2));
            canvas.textCentered(W / 2, H / 2 - 34, "游戏结束", 32, COL_DEAD, FontStyle::Bold);

            std::snprintf(buf, sizeof(buf), "本局 %d 分 · 长度 %d", g.score, (int)g.snake.size());
            canvas.textCentered(W / 2, H / 2 + 8, buf, 17, COL_TEXT);
            canvas.textCentered(W / 2, H / 2 + 44, "按空格重开", 15, COL_DIM);
        }
        else if (time < 5.0f) {
            // 开局提示，几秒后自动消失
            canvas.textCentered(W / 2, H - 28, "方向键 / WASD 转向    P 暂停", 14, COL_DIM);
        }
    }

} // namespace

// ==================== 4. 主循环 ====================

int main() {
    Loop loop(W, H, "Snake · PA2D");
    Canvas canvas(W, H, COL_BG);

    Game g;
    g.reset();

    float time = 0.0f;                    // 总时长，只用于提示和食物呼吸

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();
        time += dt;

        // --- 输入 ---
        // 方向先写进缓冲，下一拍才生效；
        // 反方向直接忽略，否则会立刻掉头撞上自己的脖子。
        if (in.keyPressed(0x26) || in.keyPressed(0x57)) {         // ↑ / W
            if (g.dy != 1) { g.nextDx = 0; g.nextDy = -1; }
        }
        if (in.keyPressed(0x28) || in.keyPressed(0x53)) {         // ↓ / S
            if (g.dy != -1) { g.nextDx = 0; g.nextDy = 1; }
        }
        if (in.keyPressed(0x25) || in.keyPressed(0x41)) {         // ← / A
            if (g.dx != 1) { g.nextDx = -1; g.nextDy = 0; }
        }
        if (in.keyPressed(0x27) || in.keyPressed(0x44)) {         // → / D
            if (g.dx != -1) { g.nextDx = 1; g.nextDy = 0; }
        }
        if (in.keyPressed(0x50) && !g.dead) g.paused = !g.paused; // P
        if (in.keyPressed(0x20) && g.dead) g.reset();             // 空格

        // --- 逻辑 ---
        // 用「累计时间」推进，而不是按帧数走：
        // 这样 60 帧和 144 帧的机器上，蛇的速度是一样的。
        if (!g.dead && !g.paused) {
            g.wait += dt;
            while (g.wait >= g.tick && !g.dead) {
                g.wait -= g.tick;
                g.step();
            }
        }

        // --- 绘制并上屏 ---
        draw(canvas, g, time);
        loop.present(canvas);
    }
    return 0;
}
