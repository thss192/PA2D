// PA2D 示例：塔防
//
// 玩法：敌人沿着一条固定路线往右走。在空地上点一下建塔，塔会自动打射程内
//       最近的敌人。钱靠打怪赚。敌人走到终点会扣命，命扣完就结束。
//
// 这个示例想讲三件事，都是塔防这类游戏的最小骨架：
//     1. 沿路径移动：把路线存成一串路点，敌人朝"下一个路点"走，
//        到了就切到再下一个。不需要任何寻路算法。
//     2. 索敌：在射程内找"最近的一个"。就这么简单，但已经够用了。
//     3. 冷却：塔开火后要等一段时间才能再开 —— 用一个倒计时控制。
//
// 建造成本、伤害、射程都放在常量里，调平衡只动那几个数。

#include <pa2d.h>

#include "palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace pa2d;

namespace {

    // ==================== 场地 ====================
    const int W = 800, H = 600;

    const float START_MONEY = 120.0f;
    const float TOWER_COST = 60.0f;
    const float TOWER_RANGE = 110.0f;
    const float TOWER_COOLDOWN = 0.55f;
    const float TOWER_DAMAGE = 22.0f;

    const float BULLET_SPEED = 520.0f;

    const float ENEMY_HP = 60.0f;
    const float ENEMY_SPEED = 55.0f;
    const float ENEMY_R = 11.0f;
    const float ENEMY_REWARD = 18.0f;

    const int START_LIVES = 10;

    // 敌人走的路线（路点）。折线走就行，不用寻路。
    const float PATH[][2] = {
        { -40,  120 },
        { 240,  120 },
        { 240,  300 },
        { 520,  300 },
        { 520,  470 },
        { 840,  470 },
    };
    const int PATH_COUNT = sizeof(PATH) / sizeof(PATH[0]);

    // 可以建塔的位置（预先划好格子，点这些格子才建）
    const float SLOTS[][2] = {
        { 120, 220 }, { 360, 200 }, { 380, 400 },
        { 640, 210 }, { 660, 380 }, { 130, 430 },
    };
    const int SLOT_COUNT = sizeof(SLOTS) / sizeof(SLOTS[0]);

    // ==================== 状态 ====================
    struct Enemy {
        float x, y;
        float hp;
        int   nextWaypoint;
    };

    struct Tower {
        float x, y;
        float cooldown;
    };

    struct Bullet {
        float x, y;
        float targetX, targetY;
    };

    struct Game {
        std::vector<Enemy> enemies;
        std::vector<Tower> towers;
        std::vector<Bullet> bullets;

        float money = START_MONEY;
        int   lives = START_LIVES;
        int   wave = 0;
        int   score = 0;
        bool  dead = false;

        float spawnWait = 1.0f;              // 距离下一只怪
        int   spawnLeft = 0;                 // 这一波还剩几只没出
        bool  lastLeft = false;              // 鼠标边沿检测

        void reset() {
            enemies.clear();
            towers.clear();
            bullets.clear();
            money = START_MONEY;
            lives = START_LIVES;
            wave = 0;
            score = 0;
            dead = false;
            spawnWait = 1.0f;
            spawnLeft = 0;
            lastLeft = false;
            nextWave();
        }

        void nextWave() {
            ++wave;
            spawnLeft = 4 + wave * 2;        // 一波比一波多
            spawnWait = 0.8f;
        }

        void update(float dt, const Input& in) {
            if (dead) return;

            // ---------- 出兵 ----------
            if (spawnLeft > 0) {
                spawnWait -= dt;
                if (spawnWait <= 0.0f) {
                    Enemy e;
                    e.x = PATH[0][0];
                    e.y = PATH[0][1];
                    e.hp = ENEMY_HP + wave * 12.0f;
                    e.nextWaypoint = 1;
                    enemies.push_back(e);

                    --spawnLeft;
                    spawnWait = std::max(0.35f, 1.1f - wave * 0.08f);
                }
            }
            else if (enemies.empty()) {
                nextWave();                  // 清完了就开下一波
            }

            // ---------- 敌人沿路径走 ----------
            for (size_t i = 0; i < enemies.size(); ++i) {
                Enemy& e = enemies[i];

                if (e.nextWaypoint >= PATH_COUNT) continue;

                const float tx = PATH[e.nextWaypoint][0];
                const float ty = PATH[e.nextWaypoint][1];
                const float dx = tx - e.x, dy = ty - e.y;
                const float dist = std::sqrt(dx * dx + dy * dy);

                if (dist < 2.0f) {
                    ++e.nextWaypoint;        // 到了，切下一个路点
                }
                else {
                    const float step = ENEMY_SPEED * dt;
                    e.x += dx / dist * step;
                    e.y += dy / dist * step;

                    if (e.x > (float)W + 40.0f) {
                        // 走到终点（或者被拖出了屏幕）
                        if (--lives <= 0) dead = true;
                        e.nextWaypoint = PATH_COUNT;   // 标记为出局
                    }
                }
            }

            // 把出局的敌人和被打死的清掉
            enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                [](const Enemy& e) { return e.hp <= 0.0f || e.nextWaypoint >= PATH_COUNT; }),
                enemies.end());

            // ---------- 建塔（鼠标点击）----------
            const bool left = in.mouseDown(0);
            const bool click = left && !lastLeft;
            lastLeft = left;

            if (click && money >= TOWER_COST) {
                const int mx = in.mouseX(), my = in.mouseY();
                for (int i = 0; i < SLOT_COUNT; ++i) {
                    const float dx = (float)mx - SLOTS[i][0];
                    const float dy = (float)my - SLOTS[i][1];
                    if (dx * dx + dy * dy > 26.0f * 26.0f) continue;   // 没点中这个格子

                    bool occupied = false;
                    for (const Tower& t : towers)
                        if (t.x == SLOTS[i][0] && t.y == SLOTS[i][1]) occupied = true;
                    if (occupied) break;

                    towers.push_back({ SLOTS[i][0], SLOTS[i][1], 0.0f });
                    money -= TOWER_COST;
                    break;
                }
            }

            // ---------- 塔开火 ----------
            for (Tower& t : towers) {
                t.cooldown -= dt;
                if (t.cooldown > 0.0f) continue;

                // 索敌：射程内最近的敌人
                int best = -1;
                float bestDist2 = TOWER_RANGE * TOWER_RANGE;
                for (size_t i = 0; i < enemies.size(); ++i) {
                    const float dx = enemies[i].x - t.x;
                    const float dy = enemies[i].y - t.y;
                    const float d2 = dx * dx + dy * dy;
                    if (d2 < bestDist2) { bestDist2 = d2; best = (int)i; }
                }
                if (best < 0) continue;

                bullets.push_back({ t.x, t.y, enemies[best].x, enemies[best].y });
                t.cooldown = TOWER_COOLDOWN;
            }

            // ---------- 子弹飞行与命中 ----------
            for (size_t i = 0; i < bullets.size();) {
                Bullet& b = bullets[i];
                const float dx = b.targetX - b.x, dy = b.targetY - b.y;
                const float dist = std::sqrt(dx * dx + dy * dy);
                const float step = BULLET_SPEED * dt;

                if (dist <= step || dist < 4.0f) {
                    // 到达目标点：找附近有没有敌人，有就扣血
                    for (Enemy& e : enemies) {
                        const float ex = b.targetX - e.x, ey = b.targetY - e.y;
                        if (ex * ex + ey * ey < (ENEMY_R * 2.0f) * (ENEMY_R * 2.0f)) {
                            e.hp -= TOWER_DAMAGE;
                            if (e.hp <= 0.0f) {
                                money += ENEMY_REWARD;
                                score += (int)ENEMY_REWARD;
                            }
                            break;
                        }
                    }
                    bullets.erase(bullets.begin() + i);
                    continue;
                }

                b.x += dx / dist * step;
                b.y += dy / dist * step;
                ++i;
            }
        }
    };

    // ==================== 绘制 ====================
    void draw(Canvas& canvas, const Game& g) {
        canvas.clear(pal::bg);

        // ---- 路径：一条宽灰带 ----
        for (int i = 0; i + 1 < PATH_COUNT; ++i)
            canvas.line(PATH[i][0], PATH[i][1], PATH[i + 1][0], PATH[i + 1][1],
                Style().stroke(0xFF26273A).width(38));

        // ---- 可建塔的格子 ----
        for (int i = 0; i < SLOT_COUNT; ++i) {
            bool occupied = false;
            for (const Tower& t : g.towers)
                if (t.x == SLOTS[i][0] && t.y == SLOTS[i][1]) occupied = true;
            if (occupied) continue;

            canvas.circle(SLOTS[i][0], SLOTS[i][1], 14.0f,
                Style().stroke(g.money >= TOWER_COST ? 0xFF45475A : 0xFF2A2B3C).width(2));
        }

        // ---- 塔 ----
        for (const Tower& t : g.towers) {
            canvas.circle(t.x, t.y, TOWER_RANGE, Style().fill(0x0C89B4FA));   // 射程
            canvas.circle(t.x, t.y, 13.0f, Style().fill(pal::info));
            canvas.circle(t.x, t.y, 5.0f, Style().fill(pal::surface));
        }

        // ---- 敌人：血量条 ----
        for (const Enemy& e : g.enemies) {
            canvas.circle(e.x, e.y, ENEMY_R, Style().fill(pal::target));

            const float ratio = std::clamp(e.hp / (ENEMY_HP + g.wave * 12.0f), 0.0f, 1.0f);
            canvas.rect(e.x - 13.0f, e.y - ENEMY_R - 9.0f, 26.0f, 4.0f,
                Style().fill(0xFF23242F).radius(2));
            canvas.rect(e.x - 13.0f, e.y - ENEMY_R - 9.0f, 26.0f * ratio, 4.0f,
                Style().fill(ratio > 0.35f ? pal::player : pal::target).radius(2));
        }

        // ---- 子弹 ----
        for (const Bullet& b : g.bullets)
            canvas.circle(b.x, b.y, 3.5f, Style().fill(pal::reward));

        // ---- 顶栏 ----
        canvas.rect(0.0f, 0.0f, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
        canvas.text(20, 14, "塔防", 19, pal::text, FontStyle::Bold);
        canvas.text(20, 38, "点圆圈建塔（60 金）", 11, pal::dim);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.0f", g.money);
        canvas.textCentered(600, 26, buf, 20, pal::reward, FontStyle::Bold);
        canvas.textCentered(600, 46, "金币", 11, pal::dim);

        std::snprintf(buf, sizeof(buf), "%d", g.wave);
        canvas.textCentered(670, 26, buf, 20, pal::info, FontStyle::Bold);
        canvas.textCentered(670, 46, "波次", 11, pal::dim);

        // 命用圆点表示
        for (int i = 0; i < g.lives && i < 10; ++i)
            canvas.circle((float)(710 + i * 9), 26.0f, 3.5f, Style().fill(pal::player));

        // ---- 结束 ----
        if (g.dead) {
            canvas.rect((float)W / 2 - 170, (float)H / 2 - 70, 340, 140,
                Style().fill(0xE6181825).radius(16).stroke(pal::line).width(2));
            canvas.textCentered(W / 2, H / 2 - 24, "防线被突破了", 28, pal::target, FontStyle::Bold);
            std::snprintf(buf, sizeof(buf), "撑到第 %d 波", g.wave);
            canvas.textCentered(W / 2, H / 2 + 14, buf, 16, pal::text);
            canvas.textCentered(W / 2, H / 2 + 44, "按 R 重来", 13, pal::dim);
        }
    }

} // namespace

int main() {
    Loop loop(W, H, "Tower · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x52)) g.reset();     // R
        g.update(loop.delta(), in);

        draw(canvas, g);
        loop.present(canvas);
    }
    return 0;
}