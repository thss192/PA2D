// PA2D 示例：太空射击
//
// 玩法：← → 或 A/D 移动飞船，空格发射。打掉敌人得分，被敌人撞到或漏过去就扣命。
//
// 这个示例想讲一件事：**会不断生灭的对象怎么管**。
//
//     子弹和敌人都是一会儿有、一会儿没有的东西。如果用固定数组，就得自己
//     维护"这个槽位空没空"，很容易出错。这里用 vector：生成就 push_back，
//     消失就 erase。为了不边遍历边删，这里用的是「先标记，再统一清理」的写法 ——
//     这是这类代码最常见的坑。
//
// 另外敌人的横向位置用正弦波，一行代码就有了"摆动"的感觉：
//     x = 出生位置 + sin(时间 * 频率 + 相位) * 摆幅

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstdlib>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;

    const float SHIP_W = 34.0f, SHIP_H = 26.0f;
    const float SHIP_Y = 540.0f;
    const float SHIP_SPEED = 460.0f;

    const float BULLET_W = 4.0f, BULLET_H = 14.0f;
    const float BULLET_SPEED = 620.0f;
    const float FIRE_INTERVAL = 0.18f;       // 两发之间的间隔（秒）

    const float ENEMY_R = 14.0f;
    const float ENEMY_SPEED = 70.0f;         // 往下飘的速度
    const float SPAWN_INTERVAL_START = 1.1f;
    const float SPAWN_INTERVAL_MIN = 0.35f;

    const int LIVES = 3;

    // ==================== 状态 ====================
    struct Bullet { float x, y; bool alive = true; };
    struct Enemy {
        float x, y;
        float phase;                          // 正弦波相位，让每个敌人摆得不一样
        bool alive = true;
    };

    struct Game {
        float shipX = W * 0.5f;
        std::vector<Bullet> bullets;
        std::vector<Enemy> enemies;

        float fireWait = 0.0f;                // 距离下一发还差多少秒
        float spawnWait = 0.0f;               // 距离下一个敌人还差多少秒
        float spawnInterval = SPAWN_INTERVAL_START;
        float time = 0.0f;

        int  score = 0;
        int  lives = LIVES;
        bool dead = false;

        void reset() {
            bullets.clear();
            enemies.clear();
            shipX = W * 0.5f;
            fireWait = spawnWait = 0.0f;
            spawnInterval = SPAWN_INTERVAL_START;
            time = 0.0f;
            score = 0;
            lives = LIVES;
            dead = false;
        }

        void update(float dt, const Input& in) {
            if (dead) return;
            time += dt;

            // ---- 飞船 ----
            if (in.keyDown(0x25) || in.keyDown(0x41)) shipX -= SHIP_SPEED * dt;   // ← / A
            if (in.keyDown(0x27) || in.keyDown(0x44)) shipX += SHIP_SPEED * dt;   // → / D
            shipX = std::clamp(shipX, SHIP_W * 0.5f, W - SHIP_W * 0.5f);

            // ---- 开火：按住就连发，但有间隔 ----
            fireWait -= dt;
            if (in.keyDown(0x20) && fireWait <= 0.0f) {
                bullets.push_back({ shipX - BULLET_W * 0.5f, SHIP_Y - SHIP_H });
                fireWait = FIRE_INTERVAL;
            }

            // ---- 生成敌人 ----
            spawnWait -= dt;
            if (spawnWait <= 0.0f) {
                Enemy e;
                e.x = 60.0f + (float)(std::rand() % (W - 120));
                e.y = -ENEMY_R;
                e.phase = (float)(std::rand() % 628) / 100.0f;   // 0 ~ 6.28
                enemies.push_back(e);

                spawnWait = spawnInterval;
                spawnInterval = std::max(SPAWN_INTERVAL_MIN, spawnInterval * 0.97f);
            }

            // ---- 子弹移动 ----
            for (Bullet& b : bullets) {
                b.y -= BULLET_SPEED * dt;
                if (b.y + BULLET_H < 0.0f) b.alive = false;      // 飞出屏幕
            }

            // ---- 敌人移动（正弦摆动 + 下落）----
            for (Enemy& e : enemies) {
                e.y += ENEMY_SPEED * dt;
                const float cx = e.x + std::sin(time * 2.2f + e.phase) * 40.0f;

                // 撞到飞船
                const float dx = cx - shipX;
                const float dy = e.y - (SHIP_Y + SHIP_H * 0.5f);
                if (dx * dx + dy * dy < (ENEMY_R + SHIP_W * 0.4f) * (ENEMY_R + SHIP_W * 0.4f)) {
                    e.alive = false;
                    if (--lives <= 0) dead = true;
                    continue;
                }

                // 漏到屏幕下方
                if (e.y - ENEMY_R > (float)H) {
                    e.alive = false;
                    if (--lives <= 0) dead = true;
                }
            }

            // ---- 子弹打敌人 ----
            for (Bullet& b : bullets) {
                if (!b.alive) continue;
                for (Enemy& e : enemies) {
                    if (!e.alive) continue;
                    const float cx = e.x + std::sin(time * 2.2f + e.phase) * 40.0f;
                    const float bx = b.x + BULLET_W * 0.5f;
                    const float by = b.y + BULLET_H * 0.5f;
                    const float dx = cx - bx, dy = e.y - by;
                    if (dx * dx + dy * dy < ENEMY_R * ENEMY_R) {
                        b.alive = false;
                        e.alive = false;
                        score += 10;
                        break;                                    // 一发只打一个
                    }
                }
            }

            // ---- 统一清理（不要在遍历中 erase）----
            bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                    [](const Bullet& b) { return !b.alive; }), bullets.end());
            enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                    [](const Enemy& e) { return !e.alive; }), enemies.end());
        }
    };

    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---- 敌人：粉色的圆环，里面点一点 ----
        for (const Enemy& e : g.enemies) {
            const float cx = e.x + std::sin(g.time * 2.2f + e.phase) * 40.0f;
            canvas.circle(cx, e.y, ENEMY_R, Style().stroke(pal::target).width(4));
            canvas.circle(cx, e.y, ENEMY_R * 0.34f, Style().fill(pal::target));
        }

        // ---- 子弹 ----
        for (const Bullet& b : g.bullets)
            canvas.rect(b.x, b.y, BULLET_W, BULLET_H, Style().fill(pal::reward).radius(2));

        // ---- 飞船：一个三角 + 两条翼 ----
        const float noseY = SHIP_Y - SHIP_H * 0.5f;
        const float tailY = SHIP_Y + SHIP_H * 0.5f;
        canvas.triangle(g.shipX, noseY,
                        g.shipX - SHIP_W * 0.5f, tailY,
                        g.shipX + SHIP_W * 0.5f, tailY,
                        Style().fill(pal::player));
        // 尾焰：长度随时间抖动
        const float flame = 10.0f + 5.0f * std::sin(g.time * 30.0f);
        canvas.triangle(g.shipX - 6.0f, tailY,
                        g.shipX + 6.0f, tailY,
                        g.shipX, tailY + flame,
                        Style().fill(0xFFF9E2AF));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "太空射击", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "← → 移动    空格 开火", 11, pal::dim);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d", g.score);
        canvas.textCentered(640, 26, buf, 20, pal::reward, FontStyle::Bold);
        canvas.textCentered(640, 46, "分数", 11, pal::dim);

        for (int i = 0; i < g.lives; ++i)
            canvas.circle((float)(710 + i * 22), 32.0f, 6.0f, Style().fill(pal::player));

        // ---- 结束 ----
        if (g.dead) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 24, "飞船被击落", 28, pal::target, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "%d 分", g.score);
            canvas.textCentered(W / 2, H / 2 + 12, buf, 16, pal::text);
            canvas.textCentered(W / 2, H / 2 + 44, "按 R 重开", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Space · PA2D");
    Canvas canvas(W, H, pal::bg);

    std::srand(4242);
    Game g;

    while (loop.next()) {
        const Input in = loop.input();

        if (g.dead && in.keyPressed(0x52)) g.reset();     // R
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}
