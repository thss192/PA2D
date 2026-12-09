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
//     阳光从天上掉，点一下收进钱包。
//     僵尸走到最左边就算输；撑过全部波次就算赢。

#include <pa2d.h>
#include "palette.h"


#include <immintrin.h>   // SSE2 光晕光栅化
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace pa2d;

// ==================== 1. 常量 ====================

const int W = 800, H = 600;

// 草坪：5 行 9 列。格子 72 px，正好放下一个植物加一点空隙。
const int ROWS = 5, COLS = 9;
const int CELL = 72;
const int LAWN_X = 96;                       // 左边留出「房子」那一侧
const int LAWN_Y = 96;                       // 卡槽下面
const int LAWN_W = COLS * CELL;              // 648
const int LAWN_H = ROWS * CELL;              // 360

const int CARD_Y = 6;                        // 卡槽里
const int CARD_W = 62, CARD_H = 74;
const int CARD_X0 = 214;                     // 让开左边的阳光计数
const int HINT_Y = 578;                      // 底部草地上的提示行

// 主菜单木牌按钮的版面：绘制和点击判定共用同一组数，避免两边对不上
const float MON_CX = 592.0f, MON_CY = 332.0f, MON_W = 344.0f, MON_H = 404.0f;
const float ROW_W = 288.0f, ROW_H = 58.0f, ROW_Y0 = 214.0f;

// 阳光：既是资源也是可点击的东西
const int SUN_VALUE = 25;
const float SUN_FALL_EVERY = 7.0f;           // 每隔多久掉一个
const float SUN_FALL_SPEED = 34.0f;
const float SUN_LIFE = 12.0f;                // 落地后多久消失

// 三种植物
enum class PlantType { Sunflower, Peashooter, WallNut, COUNT };

struct PlantInfo {
    const char* name;
    int cost;
    float cooldown;      // 种下后卡片要等这么久
    int hp;
    uint32_t color;
};

// 颜色按 palette 的规矩：绿色 = 我方，黄色 = 奖励，粉色 = 危险。
// 坚果的奶油棕 palette 里没有，单独定一个，卡片图标也用它，两处才对得上。
constexpr uint32_t kWallnutColor = 0xFFEABE84;
const PlantInfo PLANTS[(int)PlantType::COUNT] = {
    { "向日葵",   50, 5.0f, 120, pal::reward },   // 产阳光，用黄色区分职能
    { "豌豆射手", 100, 6.0f, 140, pal::player },   // 主力输出，绿色
    { "坚果墙",   50, 12.0f, 900, kWallnutColor }, // 纯肉盾，奶油棕和画面上一致
};

// 僵尸
const float ZOMBIE_SPEED = 16.0f;            // 像素/秒（走完一行约 45 秒）
const int ZOMBIE_HP = 300;
const float ZOMBIE_EAT_DPS = 55.0f;          // 每秒啃掉多少血
const float ZOMBIE_SPAWN_EVERY = 9.0f;       // 基础出怪间隔
const int ZOMBIE_WAVES = 3;                  // 三波
const int ZOMBIE_PER_WAVE = 6;               // 每波数量

// 豌豆
const float PEA_SPEED = 260.0f;
const int PEA_DAMAGE = 40;
const float SHOOT_EVERY = 1.6f;

// ==================== 2. 状态 ====================

struct Plant {
    PlantType type;
    int row, col;
    float hp;
    float timer;         // 向日葵：产阳光倒计时；豌豆：开火倒计时
    float born = 0.0f;   // 种下后经过的时间，用于「从土里弹出来」的动画
};

struct Zombie {
    float x;             // 世界坐标（像素），往左走
    int row;
    float hp;
    float eatTimer;      // 用于把「持续伤害」切成小段
    float phase = 0.0f;  // 行走相位，每只僵尸错开，走起来不整齐
    float flash = 0.0f;  // 受击闪白，被打中时置 0.12
    float dying = 0.0f;  // 死亡动画剩余时间，>0 表示正在倒下
};

struct Pea {
    float x;
    int row;
};

struct Sun {
    float x, y;
    float life;
    bool falling;
};

// 收集阳光时，阳光会飞向顶部的计数：一个纯视觉的特效实体
struct FlySun {
    float x, y;        // 当前坐标
    float t;           // 0 → 1 的进度
};

// 三个界面：主菜单 / 说明 / 游戏中
enum class Screen { Menu, Help, Playing };

struct Game {
    Plant grid[ROWS][COLS];      // 空格子用 type 无效值表示
    bool occupied[ROWS][COLS] = {};
    std::vector<Zombie> zombies;
    std::vector<Pea> peas;
    std::vector<Sun> suns;
    std::vector<FlySun> flySuns;

    int sun = 150;               // 初始阳光，够种一株向日葵 + 一个射手
    int selected = -1;           // 当前选中的植物卡片
    float cardCd[(int)PlantType::COUNT] = {};   // 各卡片的冷却

    float spawnTimer = 6.0f;     // 第一只来得晚一点，给玩家布置时间
    float sunTimer = 3.0f;
    int spawned = 0;             // 已出怪数量（用于判断波次结束）
    int killed = 0;
    Screen screen = Screen::Menu;   // 启动先进主菜单
    int menuHover = -1;
    bool lost = false;
    bool won = false;
    float shake = 0;             // 僵尸进屋时的抖动反馈

    void reset() {
        for (int r = 0; r < ROWS; ++r)
            for (int c = 0; c < COLS; ++c)
                occupied[r][c] = false;
        zombies.clear();
        peas.clear();
        suns.clear();
        flySuns.clear();
        sun = 150;
        selected = -1;
        for (int i = 0; i < (int)PlantType::COUNT; ++i) cardCd[i] = 0.0f;
        spawnTimer = 6.0f;
        sunTimer = 3.0f;
        spawned = 0;
        killed = 0;
        lost = won = false;
        shake = 0;
    }
};

// 格子中心的世界坐标
float cellCX(int col) { return (float)(LAWN_X + col * CELL + CELL / 2); }
float cellCY(int row) { return (float)(LAWN_Y + row * CELL + CELL / 2); }

// 僵尸的「有效列」：它的中心落在哪一格
int zombieCol(float x) { return (int)std::floor((x - LAWN_X) / CELL); }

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

// ==================== 4. 绘制 ====================
//
// 这一段是「用绘图原语做美术」的正经示范：不用任何图片，全部现画。
//
// 三条规矩（都是从卡通游戏美术里总结出来的）：
//   1. 光源固定在左上 —— 每个物体都是左上亮、右下暗，整屏才像一个世界
//   2. 每种材质给 3 个层次：暗部、本色、亮部。库没有渐变 API，
//      用同色系的深浅 + 半透明叠出来，反而更像手绘
//   3. 剪影优先 —— 植物圆润（亲和），僵尸前倾、手臂前伸（威胁）。
//      把颜色全去掉，光看轮廓也应该认得出是谁
//
// 另外每个物体脚下都有一层接触阴影。少了它，东西像浮在空中。

// ---- 颜色工具：没有渐变，就靠深浅和半透明堆 ----
//
// 注意 Color 的构造函数是 (a, r, g, b)，不是 (r, g, b, a)。
// 直接按 RGB 顺序写会得到一团紫色 —— 踩过一次。
// 所以统一用 rgb()，参数顺序按直觉走。
inline Color rgb(int r, int g, int b, int a = 255) {
    return Color((uint8_t)a, (uint8_t)r, (uint8_t)g, (uint8_t)b);
}
inline Color mixColor(const Color& a, const Color& b, float t) {
    return Color((uint8_t)(a.a + (b.a - a.a) * t),
                 (uint8_t)(a.r + (b.r - a.r) * t),
                 (uint8_t)(a.g + (b.g - a.g) * t),
                 (uint8_t)(a.b + (b.b - a.b) * t));
}

inline Color lift(const Color& c, float k)  { return mixColor(c, rgb(255, 255, 255, 255), k); }
inline Color shade(const Color& c, float k) { return mixColor(c, rgb(0, 0, 0, 255), k); }

// 接触阴影：椭圆，压在地面上
// ---- 萌版画法：几条硬规矩 ----
//
//   1. 头大身小。头占整个高度的四成到五成，身体和四肢都短粗
//   2. 眼睛大、占脸的比例高，一个眼睛里两个高光点（大 + 小）
//   3. 腮红。两个半透明的粉色椭圆，位置在眼睛下外侧
//   4. 去掉一切棱角。能圆就圆，描边也用圆头
//   5. 柔和过渡：用多层同心圆向光源方向偏移，模拟径向渐变

// 柔和光晕球：多层同心圆朝左上偏移，越往里越亮。
// 库没有渐变 API，这是最省事也最像手绘的替代方案。
void softSphere(Canvas& canvas, float cx, float cy, float r, const Color& base, const Color& outline) {
    canvas.circle(cx, cy, r, Style().fill(base).stroke(outline).width(2.0f));
    for (int i = 1; i <= 3; ++i) {
        const float k = (float)i * 0.22f;
        canvas.circle(cx - r * k * 0.55f, cy - r * k * 0.55f, r * (1.0f - k * 0.60f),
                      Style().fill(lift(base, k * 0.55f)));
    }
}

// 眨眼：每 period 秒眨一次，闭眼只持续 0.11 秒。
// phase 让不同个体的节奏错开，不然一片植物会同时眨眼。
bool blinking(float t, float phase, float period = 3.6f) {
    const float x = std::fmod(t + phase, period);
    return x < 0.11f;
}

// 萌眼：大黑瞳 + 大白高光 + 小白高光；闭眼时画成一条扁椭圆
void cuteEyes(Canvas& canvas, float cx, float cy, float gap, float r, bool blink) {
    for (int s = -1; s <= 1; s += 2) {
        const float ex = cx + s * gap;
        if (blink) {
            canvas.ellipse(ex, cy, r * 2.1f, r * 0.8f, Style().fill(rgb(48, 38, 34)));
            continue;
        }
        canvas.circle(ex, cy, r, Style().fill(rgb(48, 38, 34)));
        canvas.circle(ex - r * 0.30f, cy - r * 0.35f, r * 0.42f, Style().fill(rgb(255, 255, 255)));
        canvas.circle(ex + r * 0.28f, cy + r * 0.28f, r * 0.20f, Style().fill(rgb(255, 255, 255, 210)));
    }
}

// 腮红：半透明粉
void blush(Canvas& canvas, float cx, float cy, float gap, float w, float h) {
    for (int s = -1; s <= 1; s += 2)
        canvas.ellipse(cx + s * gap, cy, w, h, Style().fill(rgb(255, 150, 160, 95)));
}

// 柔和接地阴影：三层逐渐缩小，边缘不至于一刀切
void softShadow(Canvas& canvas, float cx, float cy, float w, float h) {
    canvas.ellipse(cx, cy, w, h, Style().fill(rgb(0, 0, 0, 46)));
    canvas.ellipse(cx, cy, w * 0.78f, h * 0.78f, Style().fill(rgb(0, 0, 0, 42)));
    canvas.ellipse(cx, cy, w * 0.55f, h * 0.55f, Style().fill(rgb(0, 0, 0, 38)));
}

// 小弧嘴：一段圆弧，朝下弯 = 微笑
void smile(Canvas& canvas, float cx, float cy, float r, float thickness) {
    canvas.sector(cx, cy - r * 0.5f, r, 0.62f, 2.52f, Style().fill(rgb(70, 48, 38)));
}

// 向日葵（萌版）：大脸、双层花瓣、腮红
void drawSunflower(Canvas& canvas, float cx, float cy, float t) {
    const Color petalOuter = rgb(255, 206, 84);
    const Color petalInner = rgb(255, 232, 140);
    const Color face       = rgb(226, 170, 104);

    softShadow(canvas, cx, cy + 28.0f, 40.0f, 11.0f);

    // 茎：短粗
    canvas.line(cx, cy + 14.0f, cx - 1.0f, cy + 27.0f,
                Style().stroke(rgb(96, 158, 88)).width(7.0f));
    // 叶：圆润
    canvas.ellipse(cx - 15.0f, cy + 22.0f, 18.0f, 10.0f, -0.35f,
                   Style().fill(rgb(126, 194, 110)).stroke(rgb(78, 134, 74)).width(1.4f));
    canvas.ellipse(cx + 15.0f, cy + 25.0f, 16.0f, 9.0f, 0.30f,
                   Style().fill(rgb(126, 194, 110)).stroke(rgb(78, 134, 74)).width(1.4f));

    // 整体呼吸：脸轻微上下浮动
    const float bob = std::sin(t * 1.8f) * 1.2f;
    const float fy = cy + bob;

    // 花瓣：两层，圆润饱满，角度错开
    const float sway = std::sin(t * 1.6f) * 0.05f;
    for (int layer = 0; layer < 2; ++layer) {
        const int count = 10;
        const float radius = (layer == 0) ? 18.0f : 14.5f;
        const float pw = (layer == 0) ? 15.0f : 12.0f;
        const float ph = (layer == 0) ? 17.0f : 14.0f;
        for (int i = 0; i < count; ++i) {
            const float a = (float)i * 6.2831853f / count + layer * 0.31f + sway;
            const float px = cx + std::cos(a) * radius;
            const float py = fy + std::sin(a) * radius * 0.95f;
            canvas.ellipse(px, py, pw, ph, a,
                           Style().fill(layer == 0 ? petalOuter : petalInner));
        }
    }

    // 脸：大而亮
    canvas.circle(cx, fy, 16.5f, Style().fill(face).stroke(rgb(178, 122, 68)).width(2.0f));
    canvas.circle(cx - 1.5f, fy - 2.0f, 13.5f, Style().fill(lift(face, 0.10f)));
    // 上半部再亮一点，做出球感
    canvas.ellipse(cx - 4.0f, fy - 6.0f, 16.0f, 11.0f, Style().fill(lift(face, 0.20f)));

    // 五官：眼距拉开、眼睛大，这是萌感的主要来源
    cuteEyes(canvas, cx, fy - 2.0f, 6.2f, 3.9f, blinking(t, cx * 0.013f));
    blush(canvas, cx, fy + 4.5f, 10.5f, 5.0f, 3.2f);
    smile(canvas, cx, fy + 7.0f, 4.5f, 1.6f);
}

// 豌豆射手（萌版）：头非常大、炮管短粗、身体小
void drawPeashooter(Canvas& canvas, float cx, float cy, float t, float recoil) {
    const Color body = rgb(150, 222, 126);
    const Color edge = rgb(92, 158, 82);

    softShadow(canvas, cx, cy + 29.0f, 36.0f, 10.0f);

    // 短茎
    canvas.line(cx - 1.0f, cy + 13.0f, cx - 2.0f, cy + 30.0f,
                Style().stroke(rgb(92, 158, 82)).width(7.0f));
    // 小圆叶
    canvas.ellipse(cx - 15.0f, cy + 25.0f, 16.0f, 9.0f, -0.35f,
                   Style().fill(rgb(126, 194, 110)).stroke(edge).width(1.3f));
    canvas.ellipse(cx + 14.0f, cy + 27.0f, 14.0f, 8.0f, 0.30f,
                   Style().fill(rgb(126, 194, 110)).stroke(edge).width(1.3f));

    // 呼吸
    const float breathe = 1.0f + std::sin(t * 2.4f) * 0.025f;
    const float headR = 19.0f * breathe;
    const float hy = cy - 2.0f;

    // 炮管（短粗，圆头）—— 先画，让头压住根部
    const float bx = cx + headR * 0.55f - recoil * 4.0f;
    canvas.rect(bx + 8.0f, hy + 1.0f, 18.0f, 15.0f, 0.0f,
                Style().fill(body).stroke(edge).width(1.8f).radius(7.0f));
    canvas.circle(bx + 17.0f, hy + 1.0f, 7.5f, Style().fill(edge));
    canvas.circle(bx + 17.0f, hy + 1.0f, 4.6f, Style().fill(rgb(64, 104, 58)));

    // 大头
    softSphere(canvas, cx, hy, headR, body, edge);

    // 五官
    cuteEyes(canvas, cx + 1.0f, hy - 3.0f, 6.6f, 4.4f, blinking(t, cx * 0.017f));
    blush(canvas, cx, hy + 5.0f, 12.0f, 5.2f, 3.0f);

    // 投射：开火时炮口有一下亮光
    if (recoil > 0.5f) {
        canvas.circle(bx + 17.0f, hy + 1.0f, 9.0f, Style().fill(rgb(255, 255, 200, 90)));
    }
}

// 坚果墙（萌版）：奶油色、大眼、腮红；受伤后裂开
void drawWallnut(Canvas& canvas, float cx, float cy, float hpRatio, float t) {
    const Color body = rgb(234, 190, 132);
    const Color edge = rgb(168, 116, 66);

    softShadow(canvas, cx, cy + 29.0f, 38.0f, 10.0f);

    canvas.rect(cx, cy - 1.0f, 42.0f, 56.0f, 0.0f,
                Style().fill(body).stroke(edge).width(2.0f).radius(21.0f));
    // 左上柔和高光
    canvas.ellipse(cx - 8.0f, cy - 10.0f, 20.0f, 26.0f, Style().fill(lift(body, 0.16f)));
    canvas.ellipse(cx - 9.0f, cy - 13.0f, 12.0f, 15.0f, Style().fill(lift(body, 0.28f)));
    // 底部压暗
    canvas.ellipse(cx + 1.0f, cy + 21.0f, 28.0f, 11.0f, Style().fill(rgb(0, 0, 0, 36)));

    // 裂纹：绕开五官，只走边缘
    if (hpRatio < 0.66f) {
        canvas.line(cx + 14.0f, cy - 20.0f, cx + 11.0f, cy - 10.0f, Style().stroke(edge).width(2.0f));
        canvas.line(cx + 11.0f, cy - 10.0f, cx + 15.0f, cy - 4.0f, Style().stroke(edge).width(2.0f));
    }
    if (hpRatio < 0.33f) {
        canvas.line(cx - 16.0f, cy + 4.0f, cx - 12.0f, cy + 14.0f, Style().stroke(edge).width(2.0f));
        canvas.line(cx - 12.0f, cy + 14.0f, cx - 17.0f, cy + 21.0f, Style().stroke(edge).width(2.0f));
    }

    // 五官
    cuteEyes(canvas, cx, cy - 2.0f, 7.0f, 4.6f, blinking(t, cx * 0.011f));
    blush(canvas, cx, cy + 4.0f, 12.5f, 5.4f, 3.2f);
    smile(canvas, cx, cy + 8.0f, 5.0f, 1.8f);
}

// 僵尸（萌版）：大头、小身体、短粗四肢、呆毛。不吓人，但一眼是僵尸。
void drawZombie(Canvas& canvas, const Zombie& z, float cy) {
    const Color skin   = rgb(178, 208, 168);
    const Color skinD  = rgb(132, 168, 124);
    const Color shirt  = rgb(120, 132, 168);
    const Color shirtD = rgb(84, 94, 128);
    const Color pants  = rgb(96, 94, 116);
    const Color hair   = rgb(96, 82, 68);

    const float cx = z.x;

    // 行走相位
    const float ph = z.phase * 5.0f;
    const float stride = std::sin(ph) * 5.0f;
    const float bob = std::fabs(std::sin(ph)) * 1.4f;

    softShadow(canvas, cx, cy + 32.0f, 30.0f, 9.0f);

    // 大头的僵尸：头占整体高度的四成
    const float headR = 15.0f;
    const float headY = cy - 16.0f - bob;
    const float bodyTop = headY + headR - 3.0f;    // 头压住身体一点，显得头更大
    const float hipY = bodyTop + 17.0f;

    // 腿：短粗，反向摆
    for (int side = -1; side <= 1; side += 2) {
        const float hx = cx + side * 7.0f;
        const float kx = hx + side * stride;   // 加号：两腿向两侧分开，不会在中间交叉
        canvas.line(hx, hipY, kx, hipY + 11.0f, Style().stroke(pants).width(7.5f));
        canvas.ellipse(kx + 1.5f, hipY + 12.5f, 13.0f, 6.5f, Style().fill(rgb(62, 58, 72)));
    }

    // 身体：小小的梯形
    std::vector<Point> torso = {
        Point(cx - 11.0f, bodyTop),
        Point(cx + 11.0f, bodyTop),
        Point(cx + 8.0f, hipY + 1.0f),
        Point(cx - 8.0f, hipY + 1.0f)
    };
    canvas.polygon(torso, Style().fill(shirt).stroke(shirtD).width(1.8f));

    // 短手：前伸，圆头
    for (int i = 0; i < 2; ++i) {
        const float sy2 = bodyTop + 6.0f + i * 8.0f;
        const float ex = cx - 20.0f;   // 僵尸往左走，手臂朝左前伸
        canvas.line(cx - 9.0f, sy2, ex, sy2 - 2.0f, Style().stroke(skin).width(6.5f));
        canvas.circle(ex - 3.5f, sy2 - 2.0f, 4.6f,
                      Style().fill(lift(skin, 0.10f)).stroke(skinD).width(1.2f));
    }

    // 大头
    softSphere(canvas, cx, headY, headR, skin, skinD);

    // 呆毛：三根小短线
    for (int i = -1; i <= 1; ++i) {
        const float hx = cx + i * 5.0f;
        canvas.line(hx, headY - headR + 1.0f, hx + i * 2.0f, headY - headR - 6.0f,
                    Style().stroke(hair).width(2.2f));
    }

    // 五官：大眼 + 腮红 + 小嘴（露出一颗牙）
    cuteEyes(canvas, cx, headY - 1.0f, 6.0f, 4.2f, blinking(z.phase * 6.0f, cx * 0.019f));
    blush(canvas, cx, headY + 5.5f, 9.5f, 4.6f, 2.8f);
    canvas.rect(cx, headY + 9.0f, 9.0f, 4.0f, 0.0f,
                Style().fill(rgb(58, 42, 40)).radius(2.0f));
    canvas.rect(cx - 2.0f, headY + 9.4f, 2.4f, 2.6f, 0.0f,
                Style().fill(rgb(244, 240, 220)));
}


// 阳光：光晕 + 八道缓慢旋转的光芒 + 三层球感内核
//
// 之前的版本只有五层同心圆，看着像一个「带环的圆点」；
// 加光芒之后才有「会发光的能量」的感觉 —— 而且光芒慢慢转，静止画面也有生气。
// 成本：每个阳光十来个图元，一屏最多十来个阳光，可以忽略。
// 阳光：暖色球体 + 一圈柔和星芒
//
// 原版的光晕是「扩散的光」不是「尖刺」：12 道很宽的浅色椭圆叠两圈，
// alpha 压到 40~60，边缘自然化开。球体用 16 层同心圆做径向渐变。
//
// 试过把整颗阳光烘成小图再缩放贴 —— drawResized 对透明背景处理不好，
// 会出现横向拖影。所以还是每帧用图元画，实测这部分成本可以接受。
// 阳光：调用库里的 glow 原语 —— 一次扫描同时算出径向衰减和星芒
//
// 以前用十几个 circle 叠近似，既有色带又慢（每层都是一次完整光栅化 + 混合）。
// glow 是单像素单次写入，星芒用 Chebyshev 递推算 cos(kθ)，全程乘加、走 SIMD。
// ---- 自研的「径向光晕 + 星芒」光栅化器（示例内部实现，不动库） ----
//
// 为什么不直接用 circle 叠：
//   十几个圆叠近似径向渐变，既有色带，每次都是一遍完整光栅化 + 混合。
//   这里一次扫描把「径向衰减 + 星芒 + 混合」全算完，像素只写一遍。
//
// 星芒怎么算（关键点）：
//   需要 cos(k·θ)。逐像素调 cosf 太贵。
//   用 Chebyshev 递推：T₀(c)=1, T₁(c)=c, Tₙ₊₁(c)=2c·Tₙ(c) − Tₙ₋₁(c)，
//   而 Tₖ(cos θ) ≡ cos(kθ)。所以只要算出 c = cos θ = dx/len，
//   再做 k 次「乘 2、乘、减」就得到 cos(kθ) —— 全是乘加，可以整段向量化。
//
// SIMD：SSE2 一次 4 像素（x64 基线指令集，不需要额外编译开关；
//       Web/ARM 由 compat/ 里的 SIMD 垫片提供）。余数走标量。

// 单个像素的合成（标量版，供收尾和参考）
inline void glowPixel(Buffer& buf, int x, int y,
                      float centerX, float centerY, float invR,
                      const Color& inner, const Color& outer,
                      int kRays, float strength, float cosPhase, float sinPhase) {
    const float dx = (float)x + 0.5f - centerX;
    const float dy = (float)y + 0.5f - centerY;
    const float len = std::sqrt(dx * dx + dy * dy);
    const float d = len * invR;
    if (d > 1.0f) return;

    float ray = 1.0f;
    if (kRays > 0) {
        const float c = dx / std::max(len, 1e-6f);
        float t0 = 1.0f, t1 = c;
        for (int i = 2; i <= kRays; ++i) {
            const float t2 = 2.0f * c * t1 - t0;
            t0 = t1; t1 = t2;
        }
        const float s = std::sqrt(std::max(0.0f, 1.0f - c * c));
        ray = t1 * cosPhase - s * sinPhase;
    }

    const float m1 = std::min(1.0f, std::max(0.0f, (d - 0.25f) * 2.4f));
    const float m2 = std::max(0.0f, 1.0f - d);
    const float gain = 1.0f + strength * ray * m1 * m2;

    float f = std::max(0.0f, std::min(1.0f, 1.0f - d));
    f = f * f * (3.0f - 2.0f * f);           // smoothstep，边缘更柔
    const float core = std::max(0.0f, std::min(1.0f, 1.0f - d * (1.0f / 0.34f)));

    float a = (core + (1.0f - core) * f) * gain;
    a = std::max(0.0f, std::min(1.0f, a));

    const float t = std::max(0.0f, std::min(1.0f, d));
    const float ca = (inner.a + (outer.a - inner.a) * t) / 255.0f;
    const float alpha = a * ca;
    if (alpha <= 0.002f) return;

    const int r = (int)(inner.r + (outer.r - inner.r) * t);
    const int g = (int)(inner.g + (outer.g - inner.g) * t);
    const int b = (int)(inner.b + (outer.b - inner.b) * t);

    Color& dst = buf.color[(size_t)y * buf.width + x];
    const int ia = (int)(alpha * 255.0f), inv = 255 - ia;
    dst.r = (uint8_t)((r * ia + dst.r * inv) / 255);
    dst.g = (uint8_t)((g * ia + dst.g * inv) / 255);
    dst.b = (uint8_t)((b * ia + dst.b * inv) / 255);
    dst.a = 255;
}

// 主体：SSE2 四像素一组
void drawGlow(Canvas& canvas, float centerX, float centerY, float radius,
              const Color& inner, const Color& outer,
              int rays, float rayStrength, float rayPhase) {
    if (radius <= 0.0f) return;
    Buffer& buf = canvas.getBuffer();
    if (!buf.color || buf.width <= 0 || buf.height <= 0) return;

    const float invR = 1.0f / radius;
    const int kRays = (rays < 2) ? 0 : rays;
    const float strength = std::min(1.0f, std::max(0.0f, rayStrength));
    const float cosPhase = std::cos(rayPhase);
    const float sinPhase = std::sin(rayPhase);

    const int x0 = std::max(0, (int)std::floor(centerX - radius));
    const int x1 = std::min(buf.width - 1, (int)std::ceil(centerX + radius));
    const int y0 = std::max(0, (int)std::floor(centerY - radius));
    const int y1 = std::min(buf.height - 1, (int)std::ceil(centerY + radius));
    if (x0 > x1 || y0 > y1) return;

    const __m128 cx4 = _mm_set1_ps(centerX);
    const __m128 invR4 = _mm_set1_ps(invR);
    const __m128 one4 = _mm_set1_ps(1.0f);
    const __m128 zero4 = _mm_set1_ps(0.0f);
    const __m128 two4 = _mm_set1_ps(2.0f);
    const __m128 three4 = _mm_set1_ps(3.0f);
    const __m128 eps4 = _mm_set1_ps(1e-6f);
    const __m128 invCore4 = _mm_set1_ps(1.0f / 0.34f);
    const __m128 strength4 = _mm_set1_ps(strength);
    const __m128 cosP4 = _mm_set1_ps(cosPhase);
    const __m128 sinP4 = _mm_set1_ps(sinPhase);
    const __m128 inR4 = _mm_set1_ps(inner.r / 255.0f);
    const __m128 inG4 = _mm_set1_ps(inner.g / 255.0f);
    const __m128 inB4 = _mm_set1_ps(inner.b / 255.0f);
    const __m128 outR4 = _mm_set1_ps(outer.r / 255.0f);
    const __m128 outG4 = _mm_set1_ps(outer.g / 255.0f);
    const __m128 outB4 = _mm_set1_ps(outer.b / 255.0f);
    const __m128 inA4 = _mm_set1_ps(inner.a / 255.0f);
    const __m128 outA4 = _mm_set1_ps(outer.a / 255.0f);

    for (int y = y0; y <= y1; ++y) {
        const __m128 dy4 = _mm_set1_ps((y + 0.5f) - centerY);
        int x = x0;

        for (; x + 3 <= x1; x += 4) {
            const __m128 dx4 = _mm_sub_ps(
                _mm_set_ps(x + 3.5f, x + 2.5f, x + 1.5f, x + 0.5f), cx4);

            const __m128 len = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(dx4, dx4),
                                                      _mm_mul_ps(dy4, dy4)));
            const __m128 d = _mm_mul_ps(len, invR4);
            if (_mm_movemask_ps(_mm_cmple_ps(d, one4)) == 0) continue;

            // cos θ = dx / len
            const __m128 c = _mm_div_ps(dx4, _mm_max_ps(len, eps4));

            __m128 ray = one4;
            if (kRays > 0) {
                // Chebyshev 递推得到 cos(k·θ)
                __m128 t0 = one4, t1 = c;
                for (int i = 2; i <= kRays; ++i) {
                    const __m128 t2 = _mm_sub_ps(_mm_mul_ps(two4, _mm_mul_ps(c, t1)), t0);
                    t0 = t1; t1 = t2;
                }
                // 相位：cos(kθ+φ) = cos(kθ)·cosφ − sin(kθ)·sinφ，sin 用 sqrt(1−c²) 近似
                const __m128 s = _mm_sqrt_ps(_mm_max_ps(zero4,
                                  _mm_sub_ps(one4, _mm_mul_ps(c, c))));
                ray = _mm_sub_ps(_mm_mul_ps(t1, cosP4), _mm_mul_ps(s, sinP4));
            }

            // 星芒掩码：核心外渐显、外缘消失
            const __m128 m1 = _mm_min_ps(one4, _mm_max_ps(zero4,
                                  _mm_mul_ps(_mm_sub_ps(d, _mm_set1_ps(0.25f)),
                                             _mm_set1_ps(2.4f))));
            const __m128 m2 = _mm_max_ps(zero4, _mm_sub_ps(one4, d));
            const __m128 gain = _mm_add_ps(one4, _mm_mul_ps(strength4,
                                    _mm_mul_ps(ray, _mm_mul_ps(m1, m2))));

            // 径向衰减 + 核心
            __m128 f = _mm_max_ps(zero4, _mm_min_ps(one4, _mm_sub_ps(one4, d)));
            f = _mm_mul_ps(f, _mm_mul_ps(f, _mm_sub_ps(three4, _mm_mul_ps(two4, f))));
            const __m128 core = _mm_max_ps(zero4,
                                 _mm_min_ps(one4, _mm_sub_ps(one4, _mm_mul_ps(d, invCore4))));

            __m128 a = _mm_mul_ps(_mm_add_ps(core, _mm_mul_ps(_mm_sub_ps(one4, core), f)), gain);
            a = _mm_max_ps(zero4, _mm_min_ps(one4, a));

            // 颜色内→外
            const __m128 t = _mm_max_ps(zero4, _mm_min_ps(one4, d));
            const __m128 red = _mm_add_ps(inR4, _mm_mul_ps(_mm_sub_ps(outR4, inR4), t));
            const __m128 grn = _mm_add_ps(inG4, _mm_mul_ps(_mm_sub_ps(outG4, inG4), t));
            const __m128 blu = _mm_add_ps(inB4, _mm_mul_ps(_mm_sub_ps(outB4, inB4), t));
            const __m128 ca = _mm_add_ps(inA4, _mm_mul_ps(_mm_sub_ps(outA4, inA4), t));
            const __m128 alpha = _mm_mul_ps(a, ca);

            float av[4], rv[4], gv[4], bv[4];
            _mm_storeu_ps(av, alpha);
            _mm_storeu_ps(rv, red);
            _mm_storeu_ps(gv, grn);
            _mm_storeu_ps(bv, blu);

            // 落到像素：4 次的混合开销很小，留在标量里更好读
            for (int k = 0; k < 4; ++k) {
                const int ia = (int)(av[k] * 255.0f);
                if (ia <= 0) continue;
                const int inv = 255 - ia;
                Color& dst = buf.color[(size_t)y * buf.width + x + k];
                const int r = (int)(rv[k] * 255.0f);
                const int g = (int)(gv[k] * 255.0f);
                const int b = (int)(bv[k] * 255.0f);
                dst.r = (uint8_t)((r * ia + dst.r * inv) / 255);
                dst.g = (uint8_t)((g * ia + dst.g * inv) / 255);
                dst.b = (uint8_t)((b * ia + dst.b * inv) / 255);
                dst.a = 255;
            }
        }

        // 标量收尾
        for (; x <= x1; ++x) {
            glowPixel(buf, x, y, centerX, centerY, invR, inner, outer,
                      kRays, strength, cosPhase, sinPhase);
        }
    }
}

void drawSunToken(Canvas& canvas, float x, float y, float t) {
    const float pulse = 1.0f + std::sin(t * 3.0f) * 0.05f;
    const float r = 30.0f * pulse;          // 光晕外缘

    // 一次扫描画完「径向衰减 + 星芒」：暖橙外缘、金黄核心
    drawGlow(canvas, x, y, r,
             rgb(255, 232, 120), rgb(226, 120, 20, 0),
             12, 0.62f, t * 0.40f);

    // 球体：三层实心圆，做出「蛋黄」的核
    const float core = r * 0.34f;
    canvas.circle(x, y, core, Style().fill(rgb(255, 208, 64)));
    canvas.circle(x - core * 0.12f, y - core * 0.14f, core * 0.80f,
                  Style().fill(rgb(255, 236, 130)));
    canvas.circle(x - core * 0.26f, y - core * 0.28f, core * 0.42f,
                  Style().fill(rgb(255, 252, 214)));
}

// 骷髅头：照原版碑额那种 —— 蓝灰色石质、眼窝很大、牙是几块方的
//
// 关键比例：颅骨宽圆、下颌明显窄、眼窝占脸的三分之一以上、牙块之间有缝。
void drawSkull(Canvas& canvas, float cx, float cy, float scale) {
    const float s = scale;
    const Color body   = rgb(176, 180, 196);
    const Color bodyHi = rgb(208, 212, 224);
    const Color bodyLo = rgb(118, 122, 140);
    const Color hollow = rgb(38, 40, 54);

    const float r = 26.0f * s;

    // 雕刻凹槽
    canvas.ellipse(cx, cy + r * 0.12f, r * 1.86f, r * 1.72f,
                   Style().fill(rgb(84, 86, 100, 80)));

    // 下颌（窄，先画）
    canvas.ellipse(cx, cy + r * 0.46f, r * 1.30f, r * 0.94f,
                   Style().fill(body).stroke(bodyLo).width(1.5f * s));
    // 颅骨（宽而圆）
    canvas.ellipse(cx, cy - r * 0.10f, r * 2.02f, r * 1.86f,
                   Style().fill(body).stroke(bodyLo).width(1.8f * s));
    // 左上高光
    canvas.ellipse(cx - r * 0.52f, cy - r * 0.36f, r * 0.42f, r * 0.52f, -0.3f,
                   Style().fill(rgb(224, 228, 238, 200)));
    // 右颊暗面
    canvas.ellipse(cx + r * 0.56f, cy + r * 0.18f, r * 0.36f, r * 0.52f, 0.25f,
                   Style().fill(rgb(0, 0, 0, 26)));

    // 眼窝：大、向外下倾，先一圈暗边（内阴影）再填深色
    for (int sd = -1; sd <= 1; sd += 2) {
        canvas.ellipse(cx + sd * r * 0.40f, cy - r * 0.08f, r * 0.74f, r * 0.82f, sd * 0.26f,
                       Style().fill(rgb(126, 130, 148, 190)));
        canvas.ellipse(cx + sd * r * 0.40f, cy - r * 0.08f, r * 0.58f, r * 0.66f, sd * 0.26f,
                       Style().fill(hollow));
        // 眼窝上沿的一道亮边（眶骨反光）
        canvas.ellipse(cx + sd * r * 0.40f, cy - r * 0.40f, r * 0.52f, r * 0.14f, sd * 0.26f,
                       Style().fill(rgb(198, 202, 216, 170)));
    }

    // 鼻腔：小倒三角
    canvas.polygon({ Point(cx, cy + r * 0.26f),
                     Point(cx - r * 0.13f, cy + r * 0.46f),
                     Point(cx + r * 0.13f, cy + r * 0.46f) },
                   Style().fill(hollow));

    // 牙：四块方的，之间留缝 —— 原版就是这样的
    const float ty = cy + r * 0.60f;
    const float tw = r * 0.19f, th = r * 0.26f;
    for (int i = 0; i < 4; ++i) {
        const float tx = cx - r * 0.33f + i * (tw + r * 0.045f);
        canvas.rect(tx + tw / 2, ty, tw, th, 0.0f,
                    Style().fill(body).stroke(bodyLo).width(1.1f * s).radius(r * 0.05f));
    }
}

void drawLawn(Canvas& canvas, float t) {
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            const float x0 = (float)(LAWN_X + c * CELL);
            const float y0 = (float)(LAWN_Y + r * CELL);
            const bool alt = ((r + c) & 1) != 0;
            canvas.rect(x0, y0, (float)CELL, (float)CELL,
                        Style().fill(alt ? rgb(62, 104, 54) : rgb(54, 94, 48)));

            unsigned h = (unsigned)(r * 73856093) ^ (unsigned)(c * 19349663);
            for (int i = 0; i < 9; ++i) {
                h = h * 1664525u + 1013904223u;
                const float bx = x0 + 5.0f + (float)((h >> 8) % (unsigned)(CELL - 10));
                h = h * 1664525u + 1013904223u;
                const float by = y0 + 7.0f + (float)((h >> 8) % (unsigned)(CELL - 12));
                const float len = 3.0f + (float)((h >> 16) % 3u);
                const float sway = std::sin(t * 1.25f + bx * 0.05f + by * 0.031f) * 1.3f;
                canvas.line(bx, by, bx + sway, by - len,
                            Style().stroke(alt ? rgb(80, 128, 64) : rgb(72, 118, 58)).width(1.7f));
            }
        }
    }
}

// ==================== 4.5 经典版界面 ====================
//
// 参照原版的构图：
//     主菜单   —— 墓地 + 三块墓碑当按钮，月亮、雾
//     游戏中   —— 顶部是纸质种子卡槽，左边是房子，右边草坪边上立几块墓碑
//
// 全部用绘图原语画，和游戏里的美术是同一套语言。

// 墓碑：上半圆 + 下半方，石材有层次，底部一点青苔
void drawTombstone(Canvas& canvas, float cx, float cy, float w, float h, bool lit) {
    const Color stone  = lit ? rgb(150, 156, 168) : rgb(112, 118, 132);
    const Color stoneD = rgb(74, 78, 92);
    const Color stoneL = lit ? rgb(186, 192, 204) : rgb(142, 148, 162);

    const float halfW = w / 2.0f;
    const float top = cy - h / 2.0f;
    const float bottom = cy + h / 2.0f;

    // 影子
    canvas.ellipse(cx, bottom + 4.0f, halfW * 1.25f, 8.0f, Style().fill(rgb(0, 0, 0, 60)));

    // 碑身：底下方形 + 顶上圆形
    canvas.rect(cx, (top + halfW + bottom) / 2.0f, w, bottom - (top + halfW),
                0.0f, Style().fill(stone));
    canvas.circle(cx, top + halfW, halfW, Style().fill(stone));

    // 左上高光
    canvas.ellipse(cx - halfW * 0.42f, cy - h * 0.18f, w * 0.16f, h * 0.20f,
                   Style().fill(lift(stone, 0.12f)));
    // 描边：用两段圆角矩形叠出轮廓感（库没有描边椭圆的组合）
    canvas.rect(cx, (top + halfW + bottom) / 2.0f, w, bottom - (top + halfW),
                0.0f, Style().stroke(stoneD).width(2.0f));
    canvas.circle(cx, top + halfW, halfW, Style().stroke(stoneD).width(2.0f));

    // 底部青苔
    canvas.ellipse(cx, bottom - 6.0f, halfW * 0.95f, 6.0f, Style().fill(rgb(78, 108, 64, 180)));

    // 裂纹
    canvas.line(cx + halfW * 0.45f, top + halfW * 1.4f, cx + halfW * 0.28f, cy + h * 0.16f,
                Style().stroke(stoneD).width(1.6f));
    canvas.line(cx - halfW * 0.55f, cy + h * 0.06f, cx - halfW * 0.30f, bottom - 10.0f,
                Style().stroke(stoneD).width(1.4f));

    (void)stoneL;
}

// 主菜单：夜空 + 月亮 + 墓地剪影 + 三块墓碑
// 木质招牌：木板 + 钉子 + 刻字。主菜单的按钮用它，比石碑更像原版
void drawWoodSign(Canvas& canvas, float cx, float cy, float w, float h, bool lit) {
    const Color wood  = lit ? rgb(164, 122, 74) : rgb(122, 88, 56);
    const Color edge  = rgb(74, 50, 32);
    const Color band  = lit ? rgb(142, 104, 62) : rgb(104, 74, 48);

    canvas.ellipse(cx, cy + h / 2.0f + 6.0f, w * 0.55f, 7.0f, Style().fill(rgb(0, 0, 0, 70)));

    canvas.rect(cx, cy, w, h, 0.0f, Style().fill(wood).stroke(edge).width(3.0f).radius(6.0f));
    // 两条横板缝
    canvas.line(cx - w / 2 + 4.0f, cy - h * 0.18f, cx + w / 2 - 4.0f, cy - h * 0.18f,
                Style().stroke(band).width(2.0f));
    canvas.line(cx - w / 2 + 4.0f, cy + h * 0.20f, cx + w / 2 - 4.0f, cy + h * 0.20f,
                Style().stroke(band).width(2.0f));
    // 四颗钉子
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            canvas.circle(cx + sx * (w / 2 - 8.0f), cy + sy * (h / 2 - 7.0f), 2.6f,
                          Style().fill(rgb(196, 178, 140)));
        }
    }
}

// 枯树：主干 + 几根分叉，全用 stroke 画
void drawDeadTree(Canvas& canvas, float x, float baseY, float h, float lean) {
    const Color bark = rgb(48, 40, 40);
    const float topX = x + lean;
    const float topY = baseY - h;
    canvas.line(x, baseY, topX, topY, Style().stroke(bark).width(7.0f));
    // 三根分叉
    canvas.line(topX, topY + h * 0.30f, topX - h * 0.28f, topY - h * 0.02f,
                Style().stroke(bark).width(4.0f));
    canvas.line(topX, topY + h * 0.18f, topX + h * 0.30f, topY - h * 0.10f,
                Style().stroke(bark).width(4.0f));
    canvas.line(topX - h * 0.28f, topY - h * 0.02f, topX - h * 0.40f, topY - h * 0.22f,
                Style().stroke(bark).width(2.5f));
    canvas.line(topX + h * 0.30f, topY - h * 0.10f, topX + h * 0.44f, topY - h * 0.30f,
                Style().stroke(bark).width(2.5f));
}

// 僵尸手：从画面下沿伸出来，四根手指张开。原版封面上的标志性元素
void drawZombieHand(Canvas& canvas, float x, float y) {
    const Color skin  = rgb(178, 208, 168);
    const Color skinD = rgb(126, 160, 118);
    // 袖子
    canvas.rect(x, y + 46.0f, 54.0f, 46.0f, 0.0f, Style().fill(rgb(96, 104, 132)).radius(8.0f));
    // 手腕
    canvas.rect(x, y + 20.0f, 30.0f, 34.0f, 0.0f, Style().fill(skin).stroke(skinD).width(2.0f).radius(10.0f));
    // 四根手指
    for (int i = 0; i < 4; ++i) {
        const float fx = x - 16.0f + i * 11.0f;
        const float len = 26.0f - std::fabs(i - 1.5f) * 4.0f;
        canvas.line(x + (i - 1.5f) * 7.0f, y + 6.0f, fx, y - len, Style().stroke(skin).width(9.0f));
        canvas.circle(fx, y - len, 5.0f, Style().fill(lift(skin, 0.10f)).stroke(skinD).width(1.2f));
    }
}

// ==================== 经典主菜单（白天 · 石板碑） ====================
//
// 参照原版第一章的标题画面：
//     蓝天白云 → 左边大树 → 中景红顶小屋 → 泥地小路 → 右边一块大石板碑
//     碑上刻着几个模式名，每一行都是可点的
//     左上角挂一块木牌（原版是用户信息）


// 白云：几个圆叠出来的
void drawCloud(Canvas& canvas, float x, float y, float s, uint8_t alpha) {
    const Color c = rgb(255, 255, 255, alpha);
    canvas.circle(x, y, 22.0f * s, Style().fill(c));
    canvas.circle(x - 26.0f * s, y + 6.0f * s, 17.0f * s, Style().fill(c));
    canvas.circle(x + 26.0f * s, y + 5.0f * s, 19.0f * s, Style().fill(c));
    canvas.ellipse(x, y + 12.0f * s, 52.0f * s, 15.0f * s, Style().fill(c));
}

// 白天的主菜单
void drawMenu(Canvas& canvas, int hovered, float t) {
    // ---- 天空：上深下浅 ----
    canvas.rect(0, 0, (float)W, (float)H, Style().fill(rgb(126, 196, 234)));
    canvas.rect(0, 0, (float)W, 300.0f, Style().fill(rgb(108, 182, 226)));
    canvas.rect(0, 0, (float)W, 150.0f, Style().fill(rgb(92, 170, 220)));

    // 云
    drawCloud(canvas, 160.0f + std::sin(t * 0.15f) * 12.0f, 96.0f, 1.15f, 210);
    drawCloud(canvas, 620.0f + std::sin(t * 0.11f + 2.0f) * 16.0f, 66.0f, 0.85f, 170);
    drawCloud(canvas, 400.0f + std::sin(t * 0.09f + 4.0f) * 20.0f, 150.0f, 0.7f, 130);

    // ---- 远山 ----
    canvas.polygon({ Point(0, 300), Point(200, 236), Point(420, 292),
                     Point(640, 232), Point(800, 286), Point(800, 600), Point(0, 600) },
                   Style().fill(rgb(120, 176, 120)));

    // ---- 草地 ----
    canvas.rect(0, 316.0f, (float)W, (float)H - 316.0f, Style().fill(rgb(104, 176, 74)));
    canvas.polygon({ Point(0, 360), Point(260, 340), Point(560, 366),
                     Point(800, 336), Point(800, 600), Point(0, 600) },
                   Style().fill(rgb(88, 158, 64)));

    // ---- 泥地小路：从画面下沿弯向右后方 ----
    for (int i = 0; i < 30; ++i) {
        const float k = (float)i / 29.0f;
        const float px = 214.0f + std::sin(k * 2.4f) * 90.0f - k * 30.0f;
        const float py = 596.0f - k * 150.0f;
        const float rw = 62.0f - k * 26.0f;
        canvas.ellipse(px, py, rw, rw * 0.34f, Style().fill(rgb(178, 146, 104)));
    }

    // ---- 中景小屋：红顶奶油墙（坐标按墙的实际范围算，别用偏移拍脑袋）----
    {
        const float wallCX = 300.0f, wallCY = 292.0f, wallW = 120.0f, wallH = 80.0f;
        // 墙
        canvas.rect(wallCX, wallCY, wallW, wallH, 0.0f, Style().fill(rgb(240, 226, 196)));
        // 屋顶：从墙角往外各出 8px
        canvas.polygon({ Point(wallCX - wallW / 2 - 8.0f, wallCY - wallH / 2 + 2.0f),
                         Point(wallCX, wallCY - wallH / 2 - 40.0f),
                         Point(wallCX + wallW / 2 + 8.0f, wallCY - wallH / 2 + 2.0f) },
                       Style().fill(rgb(198, 92, 78)));
        // 烟囱
        canvas.rect(wallCX + 34.0f, wallCY - wallH / 2 - 26.0f, 18.0f, 30.0f, 0.0f,
                    Style().fill(rgb(168, 128, 104)));
        // 门
        canvas.rect(wallCX - 26.0f, wallCY + 14.0f, 26.0f, 40.0f, 0.0f,
                    Style().fill(rgb(150, 106, 74)).radius(3.0f));
        // 窗
        canvas.rect(wallCX + 22.0f, wallCY - 6.0f, 22.0f, 22.0f, 0.0f,
                    Style().fill(rgb(186, 224, 244)).stroke(rgb(150, 106, 74)).width(2.0f).radius(3.0f));
        // 门前小径
        canvas.ellipse(wallCX - 26.0f, wallCY + 42.0f, 46.0f, 10.0f, Style().fill(rgb(178, 146, 104)));
    }

    // ---- 左边大树：树干 + 三团树冠 ----
    {
        const float tx = 96.0f;
        canvas.rect(tx, 284.0f, 44.0f, 268.0f, 0.0f, Style().fill(rgb(122, 88, 58)));
        canvas.rect(tx + 8.0f, 292.0f, 12.0f, 220.0f, 0.0f, Style().fill(rgb(104, 74, 48)));
        canvas.circle(tx + 22.0f, 132.0f, 78.0f, Style().fill(rgb(86, 158, 62)));
        canvas.circle(tx - 26.0f, 176.0f, 56.0f, Style().fill(rgb(74, 144, 54)));
        canvas.circle(tx + 72.0f, 178.0f, 60.0f, Style().fill(rgb(94, 168, 68)));
    }

    // ---- 石板碑 ----
    {
        // 底座
        canvas.rect(MON_CX, MON_CY + MON_H / 2 - 14.0f, MON_W + 26.0f, 46.0f, 0.0f,
                    Style().fill(rgb(96, 100, 112)).radius(8.0f));
        // 碑身
        canvas.rect(MON_CX, MON_CY, MON_W, MON_H, 0.0f,
                    Style().fill(rgb(126, 132, 148)).stroke(rgb(74, 78, 92)).width(4.0f).radius(14.0f));
        // 碑顶圆弧
        canvas.ellipse(MON_CX, MON_CY - MON_H / 2 + 8.0f, MON_W * 0.92f, 86.0f,
                       Style().fill(rgb(138, 144, 160)));
        // 两侧高光
        canvas.rect(MON_CX - MON_W / 2 + 16.0f, MON_CY, 14.0f, MON_H - 40.0f, 0.0f,
                    Style().fill(rgb(150, 156, 172)));
        // 骷髅（专门的渲染函数，碑顶居中）
        drawSkull(canvas, MON_CX, MON_CY - MON_H / 2 + 22.0f, 1.0f);
        canvas.ellipse(MON_CX, MON_CY - MON_H / 2 + 30.0f, 8.0f, 6.0f, Style().fill(rgb(52, 54, 64)));
    }

    // ---- 碑上的三行模式名（可点）----
    const char* rows[3] = { "冒险模式", "玩法说明", "重新开始" };
    for (int i = 0; i < 3; ++i) {
        const float ry = ROW_Y0 + i * ROW_H;
        const bool lit = (hovered == i);
        // 刻槽
        canvas.rect(MON_CX, ry, ROW_W, ROW_H - 10.0f, 0.0f,
                    Style().fill(lit ? rgb(96, 102, 118) : rgb(108, 114, 130)).radius(6.0f));
        canvas.rect(MON_CX, ry, ROW_W, ROW_H - 10.0f, 0.0f,
                    Style().stroke(lit ? rgb(180, 190, 206) : rgb(84, 88, 102)).width(2.0f).radius(6.0f));
        canvas.textCentered((int)MON_CX, (int)(ry - 12.0f), rows[i], 26,
                            lit ? rgb(255, 250, 220) : rgb(226, 232, 240), FontStyle::Bold);
    }

    // ---- 左上角木牌 ----
    {
        const float bx = 106.0f, by = 104.0f;
        canvas.rect(bx + 8.0f, by + 6.0f, 196.0f, 72.0f, 0.0f,
                    Style().fill(rgb(0, 0, 0, 50)).radius(6.0f));
        canvas.rect(bx, by, 196.0f, 72.0f, 0.0f,
                    Style().fill(rgb(146, 108, 68)).stroke(rgb(96, 68, 42)).width(3.0f).radius(6.0f));
        canvas.text((int)bx + 16, (int)by + 12, "欢迎回来", 17, rgb(226, 206, 168), FontStyle::Bold);
        canvas.text((int)bx + 16, (int)by + 40, "PA2D 示例", 17, rgb(200, 176, 138));
    }

    // ---- 标题 ----
    canvas.textCentered(392, 58, "植物大战僵尸", 44, rgb(40, 62, 36), FontStyle::Bold);
    canvas.textCentered(390, 55, "植物大战僵尸", 44, rgb(150, 214, 106), FontStyle::Bold);

    canvas.textCentered(W / 2, H - 22, "点石板上的模式开始 · 游戏中按 R 重来", 14, rgb(216, 236, 208));
}

void drawHelp(Canvas& canvas) {
    canvas.rect(0, 0, (float)W, (float)H, Style().fill(rgb(26, 30, 46)));
    canvas.textCentered(W / 2, 70, "玩法说明", 40, rgb(210, 232, 170), FontStyle::Bold);

    const char* lines[] = {
        "1. 点顶部的种子卡片选中植物",
        "2. 点草坪上的格子把它种下去",
        "3. 天上会掉阳光，点一下收进钱包",
        "4. 向日葵产阳光，豌豆射手打僵尸，坚果墙挡路",
        "5. 撑过三波僵尸就赢了；有僵尸走进屋就输",
        "",
        "快捷键：R 重来   Esc / 右键 回主菜单",
    };
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
        canvas.textCentered(W / 2, 160 + i * 38, lines[i], 19, rgb(196, 206, 190));
    }
    canvas.textCentered(W / 2, H - 60, "按任意键返回", 16, rgb(130, 146, 130));
}

// 游戏中顶部的纸质种子卡槽
// 顶部：天空 + 白栅栏（原版草坪上方那道）
// ==================== 静态背景（烘一次，每帧只 blit） ====================
//
// 原版的草地是「画出来的」：密到发毛的草叶、深浅斑块、零星小花。
// 每帧重画几千笔显然不划算 —— 但背景本来就不动。
//
// 所以：启动时把天空、栅栏、泥土、砖路、草地全画进一张 Canvas，
// 之后每帧只做一次 blit（一次整块拷贝）。这样背景可以画得多细都行，
// 运行时成本和一张图一样。

// 一小片草：几根长短不一的草叶，方向略有偏差
void tuft(Canvas& canvas, float x, float y, uint32_t seed, int blades, const Color& c) {
    unsigned h = seed;
    for (int i = 0; i < blades; ++i) {
        h = h * 1664525u + 1013904223u;
        const float bx = x + (float)((h >> 8) % 22u) - 11.0f;
        h = h * 1664525u + 1013904223u;
        const float by = y + (float)((h >> 8) % 14u) - 7.0f;
        h = h * 1664525u + 1013904223u;
        const float len = 4.0f + (float)((h >> 8) % 5u);
        const float lean = (float)((h >> 16) % 7u) - 3.0f;
        canvas.line(bx, by, bx + lean * 0.6f, by - len, Style().stroke(c).width(1.4f));
    }
}

// 把整个不动的场景画进 bg
void buildBackground(Canvas& bg) {
    // ---- 天空 ----
    bg.clear(rgb(146, 202, 238));
    bg.rect(0, 0, (float)W, 40.0f, Style().fill(rgb(132, 192, 234)));

    // ---- 白栅栏 ----
    for (int i = 0; i < 28; ++i) {
        const float x = 2.0f + i * 29.5f;
        bg.polygon({ Point(x, 96.0f), Point(x, 32.0f), Point(x + 9.0f, 22.0f),
                     Point(x + 17.0f, 32.0f), Point(x + 17.0f, 96.0f) },
                   Style().fill(rgb(242, 240, 230)));
        // 每块板的右侧暗边 + 板后阴影
        bg.line(x + 17.0f, 96.0f, x + 17.0f, 22.0f, Style().stroke(rgb(200, 198, 186)).width(1.6f));
        bg.rect(x + 20.0f, 58.0f, 5.0f, 78.0f, 0.0f, Style().fill(rgb(150, 200, 232)));
    }
    bg.rect(W / 2.0f, 54.0f, (float)W, 11.0f, 0.0f, Style().fill(rgb(230, 228, 216)));
    bg.rect(W / 2.0f, 80.0f, (float)W, 9.0f, 0.0f, Style().fill(rgb(214, 212, 200)));
    bg.rect(W / 2.0f, 89.0f, (float)W, 6.0f, 0.0f, Style().fill(rgb(196, 194, 182)));

    // ---- 泥土（整宽）----
    bg.rect(W / 2.0f, (96.0f + 470.0f) / 2, (float)W, 374.0f, 0.0f, Style().fill(rgb(160, 120, 78)));
    // 泥土的斑块与颗粒：深浅两种，撒一圈
    for (int i = 0; i < 260; ++i) {
        unsigned h = (unsigned)(i * 2654435761u);
        const float sx = (float)((h >> 5) % (unsigned)W);
        const float sy = 96.0f + (float)((h >> 15) % 372u);
        const bool inLawn = (sx > 92.0f && sx < 748.0f && sy > 92.0f && sy < 460.0f);
        if (inLawn) continue;
        const int v = (int)((h >> 24) % 26u);
        bg.ellipse(sx, sy, 5.0f + (float)((h >> 10) % 5u), 3.0f, 0.0f,
                   Style().fill(rgb((uint8_t)(150 + v), (uint8_t)(112 + v), (uint8_t)(72 + v))));
    }

    // ---- 草坪：底 + 斑块 + 密草 + 小花 ----
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            const float x0 = (float)(LAWN_X + c * CELL);
            const float y0 = (float)(LAWN_Y + r * CELL);
            const bool alt = ((r + c) & 1) != 0;
            bg.rect(x0, y0, (float)CELL, (float)CELL,
                    Style().fill(alt ? rgb(88, 140, 64) : rgb(78, 128, 58)));

            // 深浅斑块，打散格子的整齐感
            unsigned h = (unsigned)(r * 73856093) ^ (unsigned)(c * 19349663);
            for (int i = 0; i < 7; ++i) {
                h = h * 1664525u + 1013904223u;
                const float px = x0 + (float)((h >> 8) % (unsigned)CELL);
                h = h * 1664525u + 1013904223u;
                const float py = y0 + (float)((h >> 8) % (unsigned)CELL);
                const bool lighter = ((h >> 20) & 1u) != 0;
                bg.ellipse(px, py, 20.0f + (float)((h >> 12) % 14u), 12.0f + (float)((h >> 16) % 8u),
                           (float)((h >> 4) % 7u) * 0.12f,
                           Style().fill(lighter ? rgb(100, 156, 72, 66) : rgb(60, 108, 46, 58)));
            }
            // 密草：每格 5 丛
            for (int i = 0; i < 5; ++i) {
                h = h * 1664525u + 1013904223u;
                const float tx = x0 + (float)((h >> 8) % (unsigned)CELL);
                h = h * 1664525u + 1013904223u;
                const float ty = y0 + (float)((h >> 8) % (unsigned)CELL);
                tuft(bg, tx, ty, h, 8, alt ? rgb(104, 158, 74) : rgb(96, 148, 68));
                tuft(bg, tx + 2.0f, ty + 1.0f, h ^ 0x9E3779B9u, 4,
                     alt ? rgb(70, 120, 52) : rgb(64, 112, 48));
            }
            // 零星小花
            h = h * 1664525u + 1013904223u;
            if (((h >> 20) % 5u) == 0u) {
                const float fx = x0 + 10.0f + (float)((h >> 8) % (unsigned)(CELL - 20));
                const float fy = y0 + 10.0f + (float)((h >> 14) % (unsigned)(CELL - 20));
                bg.circle(fx, fy, 1.6f, Style().fill(rgb(246, 246, 220)));
                bg.circle(fx + 0.6f, fy - 0.5f, 0.9f, Style().fill(rgb(255, 238, 140)));
            }
        }
    }
    // 草坪外沿的暗边：让草坪「陷」进土里
    bg.rect((float)LAWN_X + LAWN_W / 2, (float)LAWN_Y - 2.0f, (float)LAWN_W, 4.0f,
            0.0f, Style().fill(rgb(122, 90, 58)));
    bg.rect((float)LAWN_X + LAWN_W / 2, (float)(LAWN_Y + LAWN_H) + 2.0f, (float)LAWN_W, 5.0f,
            0.0f, Style().fill(rgb(110, 82, 52)));
    bg.rect((float)LAWN_X - 2.0f, (float)LAWN_Y + LAWN_H / 2, 4.0f, (float)LAWN_H,
            0.0f, Style().fill(rgb(122, 90, 58)));

    // ---- 底部砖路 ----
    const float brickTop = 478.0f, brickH = 44.0f;
    bg.rect(W / 2.0f, brickTop + brickH / 2, (float)W, brickH, 0.0f, Style().fill(rgb(190, 158, 116)));
    for (int row = 0; row < 2; ++row) {
        const float y = brickTop + 11.0f + row * 22.0f;
        const float off = (row % 2) ? 16.0f : 0.0f;
        for (int i = 0; i < 26; ++i) {
            const float x = i * 32.0f + off;
            bg.rect(x + 15.0f, y, 30.0f, 20.0f, 0.0f,
                    Style().fill(rgb(200, 168, 126)).stroke(rgb(166, 134, 96)).width(1.5f));
        }
    }
    bg.rect(W / 2.0f, brickTop + brickH + 2.0f, (float)W, 5.0f, 0.0f, Style().fill(rgb(150, 118, 82)));

    // ---- 最下方草坡 ----
    bg.rect(W / 2.0f, 560.0f, (float)W, 90.0f, 0.0f, Style().fill(rgb(96, 164, 68)));
    for (int i = 0; i < 40; ++i) {
        unsigned h = (unsigned)(i * 2246822519u);
        const float tx = (float)((h >> 6) % (unsigned)W);
        const float ty = 528.0f + (float)((h >> 16) % 64u);
        tuft(bg, tx, ty, h, 7, rgb(112, 182, 80));
    }
}

void drawTopFence(Canvas& canvas) {
    canvas.rect(0, 0, (float)W, 92.0f, Style().fill(rgb(148, 204, 238)));
    // 栅栏板：一块块竖着的白板，顶部切角
    for (int i = 0; i < 27; ++i) {
        const float x = 6.0f + i * 30.0f;
        canvas.polygon({ Point(x, 92.0f), Point(x, 30.0f), Point(x + 9.0f, 20.0f),
                         Point(x + 18.0f, 30.0f), Point(x + 18.0f, 92.0f) },
                       Style().fill(rgb(240, 238, 228)));
        canvas.line(x + 18.0f, 92.0f, x + 18.0f, 20.0f, Style().stroke(rgb(206, 204, 192)).width(1.5f));
    }
    // 两道横档
    canvas.rect(W / 2.0f, 52.0f, (float)W, 11.0f, 0.0f, Style().fill(rgb(228, 226, 214)));
    canvas.rect(W / 2.0f, 76.0f, (float)W, 9.0f, 0.0f, Style().fill(rgb(214, 212, 202)));
}

// 草坪外围的泥土带 + 底部砖路
void drawLawnGround(Canvas& canvas) {
    // 泥土
    canvas.rect(W / 2.0f, (92.0f + 470.0f) / 2, (float)W, 378.0f,
                0.0f, Style().fill(rgb(158, 118, 78)));
    // 泥土上的小石子
    for (int i = 0; i < 24; ++i) {
        const unsigned h = (unsigned)(i * 2246822519u);
        const float sx = 92.0f + (float)((h >> 6) % 656u);
        const float sy = 96.0f + (float)((h >> 16) % 370u);
        if (sx > 96.0f && sx < 744.0f && sy > 96.0f && sy < 456.0f) continue;  // 别画到草坪上
        canvas.ellipse(sx, sy, 7.0f, 4.5f, Style().fill(rgb(140, 104, 68)));
    }

    // 底部砖路
    canvas.rect(W / 2.0f, 492.0f, (float)W, 46.0f, 0.0f, Style().fill(rgb(186, 154, 112)));
    for (int i = 0; i < 27; ++i) {
        const float x = i * 30.0f;
        canvas.line(x, 469.0f, x, 515.0f, Style().stroke(rgb(160, 128, 90)).width(2.0f));
    }
    canvas.line(0.0f, 492.0f, (float)W, 492.0f, Style().stroke(rgb(160, 128, 90)).width(2.0f));
    // 下方草地
    canvas.rect(W / 2.0f, 560.0f, (float)W, 90.0f, 0.0f, Style().fill(rgb(96, 166, 70)));
}

// 右上角的「菜单」按钮
void drawMenuButton(Canvas& canvas) {
    canvas.rect(736.0f, 34.0f, 96.0f, 34.0f, 0.0f,
                Style().fill(rgb(122, 78, 46)).stroke(rgb(70, 44, 26)).width(2.0f).radius(6.0f));
    canvas.textCentered(736, 25, "菜单", 17, rgb(238, 220, 186), FontStyle::Bold);
}

// 右下角的关卡进度条
void drawLevelBar(Canvas& canvas, const Game& g) {
    const float cx = 700.0f, cy = 554.0f;
    canvas.rect(cx, cy, 186.0f, 32.0f, 0.0f,
                Style().fill(rgb(72, 62, 52)).stroke(rgb(38, 30, 24)).width(2.0f).radius(8.0f));
    canvas.text(614, 546, "关卡 1-1", 14, rgb(238, 220, 186));

    // 进度条：从 690 到 786
    const float bw = 96.0f, bx0 = 690.0f;
    canvas.rect(bx0 + bw / 2.0f, cy, bw, 12.0f, 0.0f,
                Style().fill(rgb(44, 38, 32)).radius(6.0f));
    const int total = ZOMBIE_WAVES * ZOMBIE_PER_WAVE;
    const float ratio = (total > 0) ? (float)g.killed / (float)total : 0.0f;
    if (ratio > 0.02f) {
        const float w = bw * ratio;
        canvas.rect(bx0 + w / 2.0f, cy, w, 10.0f, 0.0f, Style().fill(rgb(126, 196, 92)).radius(5.0f));
    }
}
// 左上角的木框卡槽（原版就是一块木框，不是整条横栏）
void drawSeedTray(Canvas& canvas, const Game& g) {
    const float px = 16.0f, py = 10.0f, pw = 404.0f, ph = 78.0f;
    canvas.rect(px + 6.0f, py + 7.0f, pw, ph, 0.0f, Style().fill(rgb(0, 0, 0, 70)).radius(10.0f));
    canvas.rect(px, py, pw, ph, 0.0f,
                Style().fill(rgb(126, 82, 48)).stroke(rgb(68, 42, 24)).width(3.0f).radius(10.0f));
    canvas.rect(px, py, pw, ph, 0.0f,
                Style().stroke(rgb(168, 118, 72)).width(2.0f).radius(10.0f));

    // 阳光计数
    canvas.rect(96.0f, 46.0f, 92.0f, 38.0f, 0.0f,
                Style().fill(rgb(74, 56, 40)).stroke(rgb(38, 28, 20)).width(2.0f).radius(8.0f));
    canvas.circle(120.0f, 46.0f, 12.0f, Style().fill(rgb(255, 214, 96)));
    canvas.circle(120.0f, 46.0f, 7.0f, Style().fill(rgb(255, 240, 170)));
    char sunText[32];
    std::snprintf(sunText, sizeof(sunText), "%d", g.sun);
    canvas.text(138, 34, sunText, 21, rgb(255, 236, 180), FontStyle::Bold);
}
// 左边的房子：木板墙 + 屋檐 + 窗 + 门
void drawHouse(Canvas& canvas) {
    const float hx = 96.0f;          // 草坪左边界

    // 墙：木板底
    canvas.rect(0.0f, 96.0f, hx, 364.0f, 0.0f, Style().fill(rgb(104, 78, 58)));
    // 木板缝：几条横线，比纯色块有质感
    for (int i = 0; i < 9; ++i) {
        const float y = 108.0f + i * 40.0f;
        canvas.line(0.0f, y, hx, y, Style().stroke(rgb(84, 62, 46)).width(2.0f));
    }
    // 屋檐：一条从左上到右上的斜坡，盖住墙顶
    canvas.polygon({ Point(0.0f, 96.0f), Point(hx + 16.0f, 62.0f), Point(hx + 16.0f, 96.0f) },
                   Style().fill(rgb(64, 46, 36)));
    canvas.rect(hx * 0.5f, 96.0f, hx + 16.0f, 8.0f, 0.0f, Style().fill(rgb(48, 34, 26)));

    // 窗：暖光
    canvas.rect(34.0f, 190.0f, 40.0f, 46.0f, 0.0f,
                Style().fill(rgb(255, 224, 150, 230)).stroke(rgb(58, 40, 30)).width(3.0f).radius(4.0f));
    canvas.line(54.0f, 190.0f, 54.0f, 236.0f, Style().stroke(rgb(58, 40, 30)).width(2.0f));
    canvas.line(34.0f, 213.0f, 74.0f, 213.0f, Style().stroke(rgb(58, 40, 30)).width(2.0f));

    // 门
    canvas.rect(hx - 26.0f, 372.0f, 44.0f, 88.0f, 0.0f,
                Style().fill(rgb(58, 40, 30)).radius(6.0f));
    canvas.circle(hx - 8.0f, 416.0f, 3.0f, Style().fill(rgb(210, 180, 110)));
    // 台阶
    canvas.rect(hx - 34.0f, 460.0f, 56.0f, 9.0f, 0.0f, Style().fill(rgb(126, 102, 78)));
    canvas.rect(hx - 40.0f, 469.0f, 68.0f, 7.0f, 0.0f, Style().fill(rgb(104, 84, 64)));
}

void drawCards(Canvas& canvas, const Game& g) {
    for (int i = 0; i < (int)PlantType::COUNT; ++i) {
        const PlantInfo& info = PLANTS[i];
        const float x = (float)(CARD_X0 + i * (CARD_W + 8));

        const bool affordable = g.sun >= info.cost;
        const bool ready = g.cardCd[i] <= 0.0f;
        const bool usable = affordable && ready;
        const bool chosen = (g.selected == i);

        Style card = Style().fill(pal::raised).radius(10.0f);
        if (chosen) card = card.stroke(pal::playerLit).width(2.5f);
        canvas.rect(x, (float)CARD_Y, (float)CARD_W, (float)CARD_H, card);

        // 卡片里也画同一个小图标 —— 用同一套绘制函数，风格自然一致
        const float ix = x + CARD_W / 2, iy = CARD_Y + 26.0f;
        if (usable) {
            if (i == (int)PlantType::Sunflower) {
                canvas.circle(ix, iy, 13.0f, Style().fill(info.color));
                canvas.circle(ix, iy, 6.5f, Style().fill(rgb(120, 78, 40, 255)));
            } else if (i == (int)PlantType::Peashooter) {
                canvas.circle(ix, iy, 13.0f, Style().fill(info.color));
                canvas.circle(ix + 12.0f, iy, 4.5f, Style().fill(rgb(86, 150, 78, 255)));
            } else {
                canvas.rect(ix, iy, 22.0f, 28.0f, 0.0f, Style().fill(info.color).radius(10.0f));
            }
        } else {
            canvas.circle(ix, iy, 13.0f, Style().fill(pal::faint));
        }

        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 52, info.name, 12,
                            usable ? pal::text : pal::faint);
        char cost[16];
        std::snprintf(cost, sizeof(cost), "%d", info.cost);
        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 66, cost, 13,
                            affordable ? pal::reward : pal::faint);

        if (!ready) {
            const float ratio = g.cardCd[i] / info.cooldown;
            canvas.rect(x, (float)CARD_Y, (float)CARD_W, (float)CARD_H * ratio,
                        Style().fill(pal::faint).radius(10.0f));
        }
    }
}

void draw(Canvas& canvas, const Game& g, float t) {
    // ---- 界面分派 ----
    if (g.screen == Screen::Menu) { drawMenu(canvas, g.menuHover, t); return; }
    if (g.screen == Screen::Help) { drawHelp(canvas); return; }

    canvas.clear(rgb(26, 30, 46));

    // 静态背景烘一次，之后每帧只 blit —— 草地可以画到几千笔而不影响帧率
    static Canvas bgCanvas(W, H, rgb(0, 0, 0));
    static bool bgBuilt = false;
    if (!bgBuilt) {

        buildBackground(bgCanvas);
        bgBuilt = true;
    }
    canvas.blit(bgCanvas, 0, 0);
    drawSeedTray(canvas, g);
    drawCards(canvas, g);
    drawMenuButton(canvas);
    drawLevelBar(canvas, g);


    // 植物：按格子顺序画，后面的自然压住前面的
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (!g.occupied[r][c]) continue;
            const Plant& p = g.grid[r][c];
            const float cx = cellCX(c), cy = cellCY(r);

            // 种植动画：0.35 秒内从土里升起，带一圈扩散的土花
            const float born = (p.born < 0.35f) ? p.born / 0.35f : 1.0f;
            const float ease = 1.0f - (1.0f - born) * (1.0f - born);
            const float rise = (1.0f - ease) * 16.0f;
            if (born < 1.0f) {
                const float k = 1.0f - born;
                canvas.ellipse(cx, cy + 22.0f, 30.0f + k * 26.0f, 9.0f + k * 7.0f,
                               Style().fill(rgb(120, 96, 60, (int)(120 * k))));
            }
            const float py = cy + rise;

            if (p.type == PlantType::Sunflower) {
                drawSunflower(canvas, cx, py, t);
            } else if (p.type == PlantType::Peashooter) {
                // 开火后 0.15 秒内算后坐
                const float recoil = (p.timer > SHOOT_EVERY - 0.15f) ? 1.0f
                                   : (p.timer > SHOOT_EVERY - 0.30f) ? 0.5f : 0.0f;
                drawPeashooter(canvas, cx, py, t, recoil);
            } else {
                const float ratio = p.hp / (float)PLANTS[(int)p.type].hp;
                drawWallnut(canvas, cx, py, ratio, t);
            }

            if (p.hp < (float)PLANTS[(int)p.type].hp) {
                const float ratio = p.hp / (float)PLANTS[(int)p.type].hp;
                canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f, 5.0f, Style().fill(pal::faint));
                canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f * ratio, 5.0f, Style().fill(pal::target));
            }
        }
    }

    // 豌豆：小圆 + 高光，加一点点拖尾感
    for (const Pea& p : g.peas) {
        const float py = cellCY(p.row) - 6.0f;
        canvas.circle(p.x, py, 6.5f, Style().fill(rgb(150, 220, 120, 255)));
        canvas.circle(p.x - 1.5f, py - 2.0f, 2.5f, Style().fill(rgb(210, 245, 190, 255)));
    }

    // 僵尸：受击闪白；死亡时整体下沉并淡出
    for (const Zombie& z : g.zombies) {
        const float zy = cellCY(z.row);
        if (z.dying > 0.0f) {
            // 画到临时画布再按 alpha 混合，才有真正的整体淡出
            const float k = 1.0f - z.dying / 0.45f;
            static Canvas tmp(80, 110, rgb(0, 0, 0, 0));
            tmp.clear(rgb(0, 0, 0, 0));
            // 关键：临时画布以 (40,55) 为中心，坐标也要搬过去，否则画在画布外
            Zombie zz = z; zz.dying = 0.0f; zz.flash = 0.0f; zz.x = 40.0f;
            drawZombie(tmp, zz, 55.0f + k * 12.0f);
            canvas.blend(tmp, (int)(z.x - 40.0f), (int)(zy - 55.0f), (int)(255.0f * (1.0f - k)));
        } else {
            drawZombie(canvas, z, zy);
            if (z.flash > 0.0f) {
                const int a = (int)(z.flash / 0.12f * 140.0f);
                canvas.circle(z.x, zy - 20.0f, 22.0f, Style().fill(rgb(255, 255, 255, a)));
            }
        }
    }

    // 收集特效：阳光飞向顶部计数，边飞边缩小
    for (const FlySun& f : g.flySuns) {
        const float k = f.t;
        const float fx = f.x + (430.0f - f.x) * k;
        const float fy = f.y + (27.0f - f.y) * k;
        const float s = 1.0f - 0.55f * k;
        canvas.circle(fx, fy, 14.0f * s, Style().fill(rgb(255, 226, 132, (int)(220 * (1.0f - k * 0.5f)))));
        canvas.circle(fx - 2.0f * s, fy - 2.0f * s, 7.0f * s, Style().fill(rgb(255, 250, 210)));
    }

    for (const Sun& s : g.suns) drawSunToken(canvas, s.x, s.y, t);

    if (g.selected >= 0) {
        char tip[96];
        std::snprintf(tip, sizeof(tip), "点击草坪放下 %s（再点一次卡片可取消）",
                      PLANTS[g.selected].name);
        canvas.textCentered(W / 2, HINT_Y, tip, 14, pal::playerLit);
    } else {
        canvas.textCentered(W / 2, HINT_Y,
                            "点卡片选植物，点草坪种下去；天上掉的阳光点一下收走", 14, pal::dim);
    }

    if (g.lost || g.won) {
        canvas.rect(0, 0, (float)W, (float)H, Style().fill(rgb(0, 0, 0, 192)));
        canvas.textCentered(W / 2, H / 2 - 30, g.won ? "守住了！" : "僵尸进屋了…", 44,
                            g.won ? pal::player : pal::target, FontStyle::Bold);
        canvas.textCentered(W / 2, H / 2 + 30, "按 R 重新开始", 18, pal::dim);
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
