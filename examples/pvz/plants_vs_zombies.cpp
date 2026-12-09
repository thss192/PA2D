// 植物大战僵尸 · PA2D 完整示例
//
// 这个示例比 games/ 里那些大一些，目的是展示「用 PA2D 做出一个像样的作品」
// 需要哪些东西：网格、实体列表、波次、货币、点击选取与放置、简单的 AI。
//
// 结构仍然是五段式，和别的示例一致：
//     1. 常量      2. 状态     3. 规则     4. 绘制     5. 主循环
//
// 美术（萌版）：全部由 PA2D 的绘图原语即时绘制，不用任何图片文件。
// 好处是能吃到库的抗锯齿，也能做呼吸、摆动、后坐这些随时间的微动。
//
// 玩法：
//     点顶部的植物卡片选中，再点草坪放下去。
//     向日葵产阳光，豌豆射手打僵尸，坚果墙挡路。

#include <pa2d.h>
#include "palette.h"
#include "pvz_defs.h"
#include "art/pvz_art.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

// ==================== 3. 规则 ====================

void spawnZombie(Game& g) {
    if (g.spawned >= ZOMBIE_WAVES * ZOMBIE_PER_WAVE) return;

    Zombie z;
    z.row = std::rand() % ROWS;
    z.x = (float)(LAWN_X + LAWN_W + 30 + std::rand() % 40);
    z.hp = (float)ZOMBIE_HP;
    z.eatTimer = 0.0f;
    g.zombies.push_back(z);
    g.spawned++;

    // 每一波结束后稍微加快，制造一点节奏变化
    int wave = g.spawned / ZOMBIE_PER_WAVE;
    (void)wave;
}

void updateSun(Game& g, float dt) {
    for (size_t i = 0; i < g.suns.size();) {
        Sun& s = g.suns[i];
        if (s.falling) {
            s.y += SUN_FALL_SPEED * dt;
            // 落到草坪底部就停下，等玩家来收
            if (s.y > LAWN_Y + LAWN_H - 20) { s.y = (float)(LAWN_Y + LAWN_H - 20); s.falling = false; }
        } else {
            s.life -= dt;
        }
        if (s.life <= 0) g.suns.erase(g.suns.begin() + i);
        else ++i;
    }
}

void updatePlants(Game& g, float dt) {
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (!g.occupied[r][c]) continue;
            Plant& p = g.grid[r][c];
            switch (p.type) {
            case PlantType::Sunflower:
                p.timer -= dt;
                if (p.timer <= 0.0f) {
                    p.timer = 8.0f;
                    // 产在植物旁边，稍微偏一点，免得和掉落的阳光重叠
                    Sun s;
                    s.x = cellCX(c) + (float)((std::rand() % 30) - 15);
                    s.y = cellCY(r);
                    s.life = SUN_LIFE;
                    s.falling = false;
                    g.suns.push_back(s);
                }
                break;
            case PlantType::Peashooter: {
                p.timer -= dt;
                if (p.timer > 0.0f) break;
                // 只有同行有僵尸才开火，省得满屏乱飞
                bool hasTarget = false;
                for (const Zombie& z : g.zombies) {
                    if (z.row == r && z.x > cellCX(c)) { hasTarget = true; break; }
                }
                if (hasTarget) {
                    p.timer = SHOOT_EVERY;
                    Pea pea;
                    pea.x = cellCX(c) + 22.0f;
                    pea.row = r;
                    g.peas.push_back(pea);
                }
                break;
            }
            default:
                break;
            }
        }
    }
}

void updatePeas(Game& g, float dt) {
    for (size_t i = 0; i < g.peas.size();) {
        Pea& pea = g.peas[i];
        pea.x += PEA_SPEED * dt;

        // 找同行、在豌豆右边、且最近的那个僵尸 —— 打最前面的
        Zombie* hit = nullptr;
        for (Zombie& z : g.zombies) {
            if (z.row != pea.row) continue;
            if (z.x < pea.x) continue;
            if (std::abs(z.x - pea.x) > 26.0f) continue;
            if (!hit || z.x < hit->x) hit = &z;
        }
        if (hit) {
            hit->hp -= (float)PEA_DAMAGE;
            hit->flash = 0.12f;                 // 受击闪白
            g.peas.erase(g.peas.begin() + i);
            continue;
        }
        if (pea.x > LAWN_X + LAWN_W + 60) g.peas.erase(g.peas.begin() + i);
        else ++i;
    }
}

void updateZombies(Game& g, float dt) {
    for (size_t i = 0; i < g.zombies.size();) {
        Zombie& z = g.zombies[i];

        // 血量归零：先播 0.45 秒倒下动画，播完才真正移除
        if (z.hp <= 0.0f) {
            if (z.dying <= 0.0f) { z.dying = 0.45f; g.killed++; }
            z.dying -= dt;
            if (z.dying <= 0.0f) g.zombies.erase(g.zombies.begin() + i);
            else ++i;
            continue;
        }
        // 身前那一格有植物就停下来啃
        int col = zombieCol(z.x - 12.0f);
        bool eating = false;
        if (col >= 0 && col < COLS && g.occupied[z.row][col]) {
            Plant& p = g.grid[z.row][col];
            p.hp -= ZOMBIE_EAT_DPS * dt;
            eating = true;
        }
        if (!eating) z.x -= ZOMBIE_SPEED * dt;
        z.phase += dt;                       // 行走动画的相位
        if (z.flash > 0.0f) z.flash -= dt;   // 受击闪白衰减

        // 走进屋子：输
        if (z.x < LAWN_X - 10.0f) { g.lost = true; g.shake = 1.0f; }
        ++i;
    }
}

void updateWave(Game& g, float dt) {
    if (g.spawned >= ZOMBIE_WAVES * ZOMBIE_PER_WAVE) {
        // 全部出完且都清理干净才算赢
        if (g.zombies.empty() && !g.lost) g.won = true;
        return;
    }
    g.spawnTimer -= dt;
    if (g.spawnTimer <= 0.0f) {
        spawnZombie(g);
        // 越往后出得越快，但有个下限
        float base = ZOMBIE_SPAWN_EVERY - (float)(g.spawned / 4) * 1.2f;
        g.spawnTimer = std::max(2.5f, base);
    }
}

// 鼠标点击：先收阳光，再放植物，最后选卡片
void handleClick(Game& g, int mx, int my) {
    // 1) 收阳光：从后往前找，后产出的在上层
    for (int i = (int)g.suns.size() - 1; i >= 0; --i) {
        const Sun& s = g.suns[i];
        const float dx = (float)mx - s.x;
        const float dy = (float)my - s.y;
        if (dx * dx + dy * dy <= 26.0f * 26.0f) {
            g.sun += SUN_VALUE;
            // 视觉特效：阳光飞向顶部计数
            FlySun f; f.x = s.x; f.y = s.y; f.t = 0.0f;
            g.flySuns.push_back(f);
            g.suns.erase(g.suns.begin() + i);
            return;
        }
    }

    // 2) 点草坪：放植物
    if (mx >= LAWN_X && my >= LAWN_Y && mx < LAWN_X + LAWN_W && my < LAWN_Y + LAWN_H) {
        int col = (mx - LAWN_X) / CELL;
        int row = (my - LAWN_Y) / CELL;
        if (g.selected >= 0 && !g.occupied[row][col]) {
            PlantType t = (PlantType)g.selected;
            const PlantInfo& info = PLANTS[g.selected];
            if (g.sun >= info.cost && g.cardCd[g.selected] <= 0.0f) {
                Plant p;
                p.type = t;
                p.row = row;
                p.col = col;
                p.hp = (float)info.hp;
                p.timer = (t == PlantType::Sunflower) ? 5.0f : 0.6f;
                p.born = 0.0f;
                g.grid[row][col] = p;
                g.occupied[row][col] = true;
                g.sun -= info.cost;
                g.cardCd[g.selected] = info.cooldown;
                g.selected = -1;
            }
        }
        return;
    }

    // 3) 点卡片栏：选中
    if (my >= CARD_Y && my < CARD_Y + CARD_H) {
        for (int i = 0; i < (int)PlantType::COUNT; ++i) {
            float x = (float)(CARD_X0 + i * (CARD_W + 8));
            if (mx >= x && mx < x + CARD_W) {
                const PlantInfo& info = PLANTS[i];
                if (g.sun >= info.cost && g.cardCd[i] <= 0.0f) g.selected = i;
                return;
            }
        }
    }
}

void update(Game& g, float dt, const Input& in) {
    // ---- 主菜单：点墓碑 ----
    if (g.screen == Screen::Menu) {
        const int mx = in.mouseX(), my = in.mouseY();
        g.menuHover = -1;
        for (int i = 0; i < 3; ++i) {
            const float ry = ROW_Y0 + i * ROW_H;
            if (mx > MON_CX - ROW_W / 2 && mx < MON_CX + ROW_W / 2 && my > ry - ROW_H / 2 && my < ry + ROW_H / 2)
                g.menuHover = i;
        }
        static bool lastMenuClick = false;
        const bool down = in.mouseDown(0);
        if (down && !lastMenuClick && g.menuHover >= 0) {
            if (g.menuHover == 1) {
                g.screen = Screen::Help;
            } else {
                g.reset();
                g.screen = Screen::Playing;
            }
        }
        lastMenuClick = down;
        return;
    }

    // ---- 说明页：点一下或按 Esc 返回 ----
    if (g.screen == Screen::Help) {
        static bool lastHelpClick = false;
        const bool down2 = in.mouseDown(0);
        if ((down2 && !lastHelpClick) || in.keyPressed(0x1B)) g.screen = Screen::Menu;
        lastHelpClick = down2;
        return;
    }

    // ---- 游戏中：Esc / 右键回主菜单 ----
    if (in.keyPressed(0x1B) || in.mouseDown(1)) { g.screen = Screen::Menu; return; }

    if (g.lost || g.won) return;

    for (int i = 0; i < (int)PlantType::COUNT; ++i)
        if (g.cardCd[i] > 0.0f) g.cardCd[i] -= dt;

    // 鼠标只在「按下那一下」生效，否则会连发
    static bool lastLeft = false;
    const bool left = in.mouseDown(0);
    if (left && !lastLeft) handleClick(g, in.mouseX(), in.mouseY());
    lastLeft = left;

    updateSun(g, dt);
    updatePlants(g, dt);
    updatePeas(g, dt);
    updateZombies(g, dt);
    updateWave(g, dt);

    // 种植动画计时
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g.occupied[r][c]) g.grid[r][c].born += dt;

    // 阳光飞向 HUD：0.55 秒走完
    for (size_t i = 0; i < g.flySuns.size();) {
        g.flySuns[i].t += dt / 0.55f;
        if (g.flySuns[i].t >= 1.0f) g.flySuns.erase(g.flySuns.begin() + i);
        else ++i;
    }
    if (g.shake > 0.0f) g.shake = std::max(0.0f, g.shake - dt * 2.0f);

    g.sunTimer -= dt;
    if (g.sunTimer <= 0.0f && g.suns.size() < 6) {
        g.sunTimer = SUN_FALL_EVERY;
        Sun s;
        s.x = (float)(LAWN_X + 40 + std::rand() % (LAWN_W - 80));
        s.y = (float)(LAWN_Y - 20);
        s.life = SUN_LIFE + 40.0f;   // 掉下来还要时间，给足存活
        s.falling = true;
        g.suns.push_back(s);
    }
}


// ==================== 5. 主循环 ====================

int main() {
    Loop loop(W, H, "Plants vs Zombies · PA2D");
    Canvas canvas(W, H, pal::bg);

    Game g;
    g.reset();
    float time = 0.0f;                     // 驱动呼吸、摆动、脉动

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();
        time += dt;

        if (in.keyPressed(0x52)) g.reset();   // R

        update(g, dt, in);
        draw(canvas, g, time);
        loop.present(canvas);
    }
    return 0;
}
