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
const int LAWN_Y = 84;                       // 顶栏下面
const int LAWN_W = COLS * CELL;              // 648
const int LAWN_H = ROWS * CELL;              // 360

// 顶部卡片栏
const int CARD_Y = LAWN_Y + LAWN_H + 16;     // 460
const int CARD_W = 76, CARD_H = 96;
const int CARD_X0 = LAWN_X;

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
            float x = (float)(CARD_X0 + i * (CARD_W + 12));
            if (mx >= x && mx < x + CARD_W) {
                const PlantInfo& info = PLANTS[i];
                if (g.sun >= info.cost && g.cardCd[i] <= 0.0f) g.selected = i;
                return;
            }
        }
    }
}

void update(Game& g, float dt, const Input& in) {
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

// 阳光（萌版）：柔和光晕 + 亮核，整体脉动
void drawSunToken(Canvas& canvas, float x, float y, float t) {
    const float pulse = 1.0f + std::sin(t * 3.0f) * 0.07f;
    const float r = 12.0f * pulse;

    // 外发光：五层同心圆，alpha 递减 —— 没有渐变 API 时的标准做法
    for (int i = 5; i >= 1; --i) {
        const float k = (float)i / 5.0f;
        canvas.circle(x, y, r * (1.0f + k * 0.85f),
                      Style().fill(rgb(255, 222, 120, (int)(26 * (1.0f - k) + 14))));
    }
    canvas.circle(x, y, r, Style().fill(rgb(255, 226, 132)).stroke(rgb(238, 190, 76)).width(1.6f));
    canvas.circle(x - r * 0.15f, y - r * 0.15f, r * 0.62f, Style().fill(rgb(255, 244, 190)));
    canvas.circle(x - r * 0.3f, y - r * 0.34f, r * 0.30f, Style().fill(rgb(255, 255, 250)));
}

// 草地：两层绿 + 每格几片草叶。
// 草叶的位置用「格子坐标」散列出来，而不是随机数 —— 否则每帧都在跳，像电视雪花。
// 草叶还有一点随风摆动，是整块画面里最便宜的生气。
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

void drawCards(Canvas& canvas, const Game& g) {
    for (int i = 0; i < (int)PlantType::COUNT; ++i) {
        const PlantInfo& info = PLANTS[i];
        const float x = (float)(CARD_X0 + i * (CARD_W + 12));

        const bool affordable = g.sun >= info.cost;
        const bool ready = g.cardCd[i] <= 0.0f;
        const bool usable = affordable && ready;
        const bool chosen = (g.selected == i);

        Style card = Style().fill(pal::raised).radius(10.0f);
        if (chosen) card = card.stroke(pal::playerLit).width(2.5f);
        canvas.rect(x, (float)CARD_Y, (float)CARD_W, (float)CARD_H, card);

        // 卡片里也画同一个小图标 —— 用同一套绘制函数，风格自然一致
        const float ix = x + CARD_W / 2, iy = CARD_Y + 34.0f;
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

        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 62, info.name, 13,
                            usable ? pal::text : pal::faint);
        char cost[16];
        std::snprintf(cost, sizeof(cost), "%d", info.cost);
        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 80, cost, 14,
                            affordable ? pal::reward : pal::faint);

        if (!ready) {
            const float ratio = g.cardCd[i] / info.cooldown;
            canvas.rect(x, (float)CARD_Y, (float)CARD_W, (float)CARD_H * ratio,
                        Style().fill(pal::faint).radius(10.0f));
        }
    }
}

void draw(Canvas& canvas, const Game& g, float t) {
    canvas.clear(pal::bg);

    canvas.rect(0, 0, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
    canvas.text(24, 16, "植物大战僵尸", 24, pal::text, FontStyle::Bold);

    canvas.circle(430.0f, 27.0f, 11.0f, Style().fill(pal::reward));
    canvas.circle(427.0f, 24.0f, 5.0f, Style().fill(lift(rgb(255, 226, 130, 255), 0.5f)));
    char sunText[32];
    std::snprintf(sunText, sizeof(sunText), "%d", g.sun);
    canvas.text(448, 16, sunText, 24, pal::reward, FontStyle::Bold);

    char waveText[64];
    std::snprintf(waveText, sizeof(waveText), "已消灭 %d / %d", g.killed,
                  ZOMBIE_WAVES * ZOMBIE_PER_WAVE);
    canvas.text(586, 20, waveText, 15, pal::dim);

    drawLawn(canvas, t);
    drawCards(canvas, g);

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
        canvas.textCentered(W / 2, CARD_Y + CARD_H + 18, tip, 14, pal::playerLit);
    } else {
        canvas.textCentered(W / 2, CARD_Y + CARD_H + 18,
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
