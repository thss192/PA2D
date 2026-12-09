// 植物大战僵尸 · PA2D 完整示例
//
// 这个示例比 games/ 里那些大一些，目的是展示「用 PA2D 做出一个像样的作品」
// 需要哪些东西：网格、实体列表、波次、货币、点击选取与放置、简单的 AI。
//
// 结构仍然是五段式，和别的示例一致：
//     1. 常量      2. 状态     3. 规则     4. 绘制     5. 主循环
//
// 美术：全部由 PA2D 的绘图原语即时绘制，不用任何图片文件。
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
const PlantInfo PLANTS[(int)PlantType::COUNT] = {
    { "向日葵",   50, 5.0f, 120, pal::reward },   // 产阳光，用黄色区分职能
    { "豌豆射手", 100, 6.0f, 140, pal::player },   // 主力输出，绿色
    { "坚果墙",   50, 12.0f, 900, pal::extra },   // 纯肉盾，紫色表示不同类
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
    float timer;     // 向日葵：产阳光倒计时；豌豆：开火倒计时
};

struct Zombie {
    float x;         // 世界坐标（像素），往左走
    int row;
    float hp;
    float eatTimer;  // 用于把「持续伤害」切成小段
    float phase = 0.0f;   // 行走动画的相位，每只僵尸错开一点看起来才不整齐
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

struct Game {
    Plant grid[ROWS][COLS];      // 空格子用 type 无效值表示
    bool occupied[ROWS][COLS] = {};
    std::vector<Zombie> zombies;
    std::vector<Pea> peas;
    std::vector<Sun> suns;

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

        if (z.hp <= 0.0f) { g.killed++; g.zombies.erase(g.zombies.begin() + i); continue; }

        // 身前那一格有植物就停下来啃
        int col = zombieCol(z.x - 12.0f);
        bool eating = false;
        if (col >= 0 && col < COLS && g.occupied[z.row][col]) {
            Plant& p = g.grid[z.row][col];
            p.hp -= ZOMBIE_EAT_DPS * dt;
            eating = true;
            if (p.hp <= 0.0f) g.occupied[z.row][col] = false;
        }
        if (!eating) z.x -= ZOMBIE_SPEED * dt;
        z.phase += dt;                       // 行走动画的相位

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
void groundShadow(Canvas& canvas, float cx, float cy, float w, float h, uint8_t alpha) {
    canvas.ellipse(cx, cy, w, h, Style().fill(rgb(0, 0, 0, alpha)));
}

// 向日葵：12 片花瓣分两层，随风轻微摆动；花心是同心圆堆出的球感
void drawSunflower(Canvas& canvas, float cx, float cy, float t) {
    const Color petalOuter = rgb(255, 214, 92, 255);
    const Color petalInner = rgb(255, 236, 150, 255);
    const Color core       = rgb(140, 92, 48, 255);

    groundShadow(canvas, cx, cy + 27.0f, 40.0f, 10.0f, 70);

    // 茎：两段折线，比直线自然
    canvas.line(cx, cy + 12.0f, cx + 1.0f, cy + 26.0f, Style().stroke(rgb(88, 150, 82, 255)).width(5.0f));
    // 叶
    canvas.ellipse(cx - 11.0f, cy + 21.0f, 20.0f, 10.0f, -0.25f,
                   Style().fill(rgb(120, 186, 106, 255)).stroke(rgb(74, 128, 70, 255)).width(1.2f));
    canvas.ellipse(cx + 12.0f, cy + 24.0f, 18.0f, 9.0f, 0.22f,
                   Style().fill(rgb(120, 186, 106, 255)).stroke(rgb(74, 128, 70, 255)).width(1.2f));

    // 花瓣：两层，外层深一点、更大，错开半格角度
    const float sway = std::sin(t * 1.6f) * 0.06f;
    for (int layer = 0; layer < 2; ++layer) {
        const int count = 12;
        const float radius = (layer == 0) ? 17.5f : 15.0f;
        const float pw = (layer == 0) ? 11.0f : 9.5f;
        const float ph = (layer == 0) ? 13.0f : 11.0f;
        for (int i = 0; i < count; ++i) {
            const float a = (float)i * 6.2831853f / count + layer * 0.26f + sway;
            const float px = cx + std::cos(a) * radius;
            const float py = cy + std::sin(a) * radius * 0.92f;
            const Color c = (layer == 0) ? petalOuter : petalInner;
            canvas.ellipse(px, py, pw, ph, a, Style().fill(c));
        }
    }
    // 花瓣再叠一圈更亮的，做出体积
    for (int i = 0; i < 8; ++i) {
        const float a = (float)i * 6.2831853f / 8 + sway;
        canvas.ellipse(cx + std::cos(a) * 11.0f, cy + std::sin(a) * 10.0f, 8.0f, 9.0f, a,
                       Style().fill(rgb(255, 246, 190, 160)));
    }

    // 花心：三层同心圆，左上偏移制造球感
    canvas.circle(cx, cy, 14.0f, Style().fill(core).stroke(rgb(96, 62, 32, 255)).width(1.4f));
    canvas.circle(cx - 1.5f, cy - 1.5f, 11.0f, Style().fill(lift(core, 0.12f)));
    canvas.circle(cx - 3.0f, cy - 3.0f, 7.0f, Style().fill(lift(core, 0.22f)));

    // 表情：眼睛 + 高光 + 嘴
    canvas.ellipse(cx - 5.0f, cy - 2.0f, 3.4f, 4.6f, Style().fill(rgb(58, 38, 22, 255)));
    canvas.ellipse(cx + 5.0f, cy - 2.0f, 3.4f, 4.6f, Style().fill(rgb(58, 38, 22, 255)));
    canvas.circle(cx - 6.0f, cy - 3.6f, 1.0f, Style().fill(rgb(255, 255, 255, 220)));
    canvas.circle(cx + 4.0f, cy - 3.6f, 1.0f, Style().fill(rgb(255, 255, 255, 220)));
    canvas.sector(cx, cy + 4.0f, 4.0f, 0.35f, 2.79f, Style().fill(rgb(58, 38, 22, 255)));
}

// 豌豆射手：球头 + 炮管。开火时炮管回缩一点（recoil）
void drawPeashooter(Canvas& canvas, float cx, float cy, float t, float recoil) {
    const Color body = rgb(126, 206, 106, 255);
    const Color dark = rgb(86, 150, 78, 255);

    groundShadow(canvas, cx, cy + 27.0f, 38.0f, 10.0f, 70);

    // 茎 + 叶
    canvas.line(cx, cy + 12.0f, cx - 1.0f, cy + 30.0f, Style().stroke(rgb(74, 132, 70, 255)).width(8.0f));
    canvas.ellipse(cx - 16.0f, cy + 24.0f, 17.0f, 9.0f, -0.3f,
                   Style().fill(rgb(118, 184, 104, 255)).stroke(dark).width(1.1f));
    canvas.ellipse(cx + 16.0f, cy + 27.0f, 15.0f, 8.0f, 0.25f,
                   Style().fill(rgb(118, 184, 104, 255)).stroke(dark).width(1.1f));

    // 呼吸：整体轻微缩放
    const float breathe = 1.0f + std::sin(t * 2.2f) * 0.02f;
    const float headR = 14.5f * breathe;

    // 头：三层球
    canvas.circle(cx, cy, headR, Style().fill(body).stroke(dark).width(1.4f));
    canvas.circle(cx - 2.0f, cy - 2.0f, headR * 0.78f, Style().fill(lift(body, 0.10f)));
    canvas.circle(cx - 4.5f, cy - 4.5f, headR * 0.42f, Style().fill(lift(body, 0.30f)));

    // 炮管：从头的右侧伸出，开火时向后缩
    const float bx = cx + headR * 0.75f - recoil * 3.0f;
    // 注意：rect 有「左上角」和「中心+角度」两个重载，这里要的是后者
    canvas.rect(bx + 9.0f, cy, 20.0f, 13.0f, 0.0f, Style().fill(body).stroke(dark).width(1.3f));
    canvas.circle(bx + 18.0f, cy, 6.6f, Style().fill(dark));
    canvas.circle(bx + 18.0f, cy, 4.2f, Style().fill(rgb(58, 96, 54, 255)));

    // 眼睛
    canvas.ellipse(cx + 1.0f, cy - 4.0f, 3.2f, 4.4f, Style().fill(rgb(42, 62, 38, 255)));
    canvas.circle(cx + 0.2f, cy - 5.4f, 1.1f, Style().fill(rgb(255, 255, 255, 230)));
}

// 坚果墙：胶囊身 + 高光 + 表情。受伤后裂一道缝
void drawWallnut(Canvas& canvas, float cx, float cy, float hpRatio) {
    const Color body = rgb(214, 160, 96, 255);
    const Color edge = rgb(146, 100, 52, 255);

    groundShadow(canvas, cx, cy + 28.0f, 40.0f, 10.0f, 70);

    // 中心定位重载：rect(中心x, 中心y, 宽, 高, 角度, style)
    canvas.rect(cx, cy - 2.0f, 40.0f, 54.0f, 0.0f, Style().fill(body).stroke(edge).width(1.6f).radius(18.0f));
    canvas.ellipse(cx - 7.0f, cy - 8.0f, 22.0f, 30.0f, Style().fill(lift(body, 0.22f)));
    // 底部暗面
    canvas.ellipse(cx + 2.0f, cy + 20.0f, 30.0f, 12.0f, Style().fill(rgb(0, 0, 0, 40)));

    // 裂缝：按血量
    if (hpRatio < 0.66f) {
        canvas.line(cx + 8.0f, cy - 20.0f, cx + 4.0f, cy - 6.0f, Style().stroke(edge).width(1.8f));
        canvas.line(cx + 4.0f, cy - 6.0f, cx + 9.0f, cy + 2.0f, Style().stroke(edge).width(1.8f));
    }
    if (hpRatio < 0.33f) {
        canvas.line(cx - 10.0f, cy + 2.0f, cx - 5.0f, cy + 12.0f, Style().stroke(edge).width(1.8f));
        canvas.line(cx - 5.0f, cy + 12.0f, cx - 11.0f, cy + 20.0f, Style().stroke(edge).width(1.8f));
    }

    // 表情
    canvas.ellipse(cx - 6.0f, cy - 4.0f, 3.2f, 4.2f, Style().fill(rgb(72, 46, 26, 255)));
    canvas.ellipse(cx + 6.0f, cy - 4.0f, 3.2f, 4.2f, Style().fill(rgb(72, 46, 26, 255)));
    canvas.circle(cx - 7.0f, cy - 5.4f, 0.9f, Style().fill(rgb(255, 255, 255, 200)));
    canvas.circle(cx + 5.0f, cy - 5.4f, 0.9f, Style().fill(rgb(255, 255, 255, 200)));
    canvas.ellipse(cx, cy + 8.0f, 7.0f, 4.0f, Style().fill(rgb(120, 78, 44, 255)));
}

// 僵尸：前倾、头大、手臂前伸 —— 这三条决定了「一眼认得出是僵尸」
// 僵尸：前倾、头大、手臂前伸 —— 这三条决定了「一眼认得出是僵尸」
//
// 比例（总高约 78px）：
//     头   直径 26
//     躯干 高 30、肩宽 26
//     腿   长 20
// 头几乎和肩膀一样宽，这是刻意的：小尺寸下细节会糊，只有头能承载表情。
void drawZombie(Canvas& canvas, const Zombie& z) {
    const Color skin   = rgb(158, 192, 146);
    const Color skinD  = rgb(116, 150, 108);
    const Color shirt  = rgb(104, 116, 150);
    const Color shirtD = rgb(72, 82, 112);
    const Color pants  = rgb(84, 82, 102);
    const Color shoe   = rgb(58, 54, 66);
    const Color hair   = rgb(66, 58, 50);

    const float cx = z.x;
    const float cy = cellCY(z.row);

    // 行走相位：每只僵尸错开，一群僵尸不会同时迈步
    const float ph = z.phase * 5.0f;
    const float stride = std::sin(ph) * 7.0f;
    const float bob = std::fabs(std::sin(ph)) * 1.6f;

    groundShadow(canvas, cx, cy + 34.0f, 32.0f, 9.0f, 90);

    const float hipY = cy + 12.0f - bob;      // 胯部
    const float lean = -3.0f;                 // 整体前倾

    // ---- 腿：大腿一段折到小腿，两腿反向摆 ----
    for (int side = -1; side <= 1; side += 2) {
        const float hx = cx + side * 5.0f + lean;
        const float kx = hx - side * stride;
        canvas.line(hx, hipY, kx, hipY + 12.0f, Style().stroke(pants).width(8.0f));
        canvas.line(kx, hipY + 12.0f, kx, hipY + 18.0f, Style().stroke(pants).width(7.0f));
        // 鞋
        canvas.ellipse(kx + 1.5f, hipY + 20.0f, 13.0f, 6.0f, Style().fill(shoe));
    }

    // ---- 躯干：肩膀比胯宽，整体前倾 ----
    const float shoulderY = hipY - 30.0f;
    std::vector<Point> torso = {
        Point(cx - 13.0f + lean, shoulderY),
        Point(cx + 13.0f + lean, shoulderY + 1.5f),
        Point(cx + 9.0f + lean, hipY + 1.0f),
        Point(cx - 9.0f + lean, hipY)
    };
    canvas.polygon(torso, Style().fill(shirt).stroke(shirtD).width(1.6f));

    // 破口：露出的皮肤，一个三角够用了
    canvas.polygon({ Point(cx - 7.0f + lean, hipY - 8.0f),
                     Point(cx - 1.0f + lean, hipY - 19.0f),
                     Point(cx + 4.0f + lean, hipY - 5.0f) },
                   Style().fill(skinD));

    // ---- 手臂：从肩膀前伸，两段 ----
    for (int i = 0; i < 2; ++i) {
        const float sy2 = shoulderY + 6.0f + i * 8.0f;
        const float ex = cx + 16.0f + lean;
        const float ey = sy2 + 2.0f;
        canvas.line(cx + 9.0f + lean, sy2, ex, ey, Style().stroke(skin).width(7.0f));
        canvas.line(ex, ey, ex + 7.0f, ey - 2.0f, Style().stroke(skin).width(6.0f));
        // 手
        canvas.circle(ex + 9.0f, ey - 2.0f, 4.0f,
                      Style().fill(lift(skin, 0.10f)).stroke(skinD).width(1.0f));
    }

    // ---- 头 ----
    const float headY = shoulderY - 11.0f;
    const float headR = 13.0f;
    canvas.circle(cx + lean, headY, headR, Style().fill(skin).stroke(skinD).width(1.5f));
    // 下半脸压暗，做出球感
    canvas.ellipse(cx + lean, headY + 8.0f, 19.0f, 9.0f, Style().fill(rgb(0, 0, 0, 30)));
    // 乱发
    for (int i = 0; i < 5; ++i) {
        const float hx = cx + lean - 8.0f + i * 4.0f;
        canvas.line(hx, headY - 11.0f, hx + 1.5f, headY - 17.0f, Style().stroke(hair).width(2.2f));
    }
    // 眼窝 + 红点
    canvas.ellipse(cx + lean - 5.0f, headY - 1.0f, 7.5f, 8.5f, Style().fill(rgb(84, 108, 82)));
    canvas.ellipse(cx + lean + 5.0f, headY - 1.0f, 7.5f, 8.5f, Style().fill(rgb(84, 108, 82)));
    canvas.circle(cx + lean - 5.0f, headY - 1.0f, 1.8f, Style().fill(rgb(236, 72, 72)));
    canvas.circle(cx + lean + 5.0f, headY - 1.0f, 1.8f, Style().fill(rgb(236, 72, 72)));
    // 嘴 + 牙
    canvas.rect(cx + lean, headY + 7.0f, 12.0f, 5.0f, 0.0f,
                Style().fill(rgb(52, 34, 34)).radius(2.0f));
    for (int i = 0; i < 3; ++i) {
        canvas.rect(cx + lean - 3.5f + i * 3.5f, headY + 7.4f, 2.0f, 2.4f, 0.0f,
                    Style().fill(rgb(238, 232, 208)));
    }
}

// 阳光：外发光 + 亮核。脉动让它在静止画面里也「活」着
void drawSunToken(Canvas& canvas, float x, float y, float t) {
    const float pulse = 1.0f + std::sin(t * 3.0f) * 0.06f;

    canvas.circle(x, y, 21.0f * pulse, Style().fill(rgb(255, 214, 92, 90)));
    canvas.circle(x, y, 16.0f * pulse, Style().fill(rgb(255, 224, 120, 150)));
    canvas.circle(x, y, 12.5f * pulse,
                  Style().fill(rgb(255, 226, 130, 255)).stroke(rgb(236, 186, 64, 255)).width(1.2f));
    canvas.circle(x - 3.0f * pulse, y - 3.0f * pulse, 6.0f * pulse,
                  Style().fill(rgb(255, 248, 206, 255)));
    canvas.circle(x - 4.5f * pulse, y - 4.5f * pulse, 2.6f * pulse,
                  Style().fill(rgb(255, 255, 255, 240)));
}

void drawLawn(Canvas& canvas) {
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            // 深浅相间，一眼看出格子边界；不用描边，省得画面碎
            uint32_t fill = ((r + c) & 1) ? pal::surface : pal::line;
            canvas.rect((float)(LAWN_X + c * CELL), (float)(LAWN_Y + r * CELL),
                        (float)CELL, (float)CELL, Style().fill(fill));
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

    drawLawn(canvas);
    drawCards(canvas, g);

    // 植物：按格子顺序画，后面的自然压住前面的
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            if (!g.occupied[r][c]) continue;
            const Plant& p = g.grid[r][c];
            const float cx = cellCX(c), cy = cellCY(r);

            if (p.type == PlantType::Sunflower) {
                drawSunflower(canvas, cx, cy, t);
            } else if (p.type == PlantType::Peashooter) {
                // 开火后 0.15 秒内算后坐
                const float recoil = (p.timer > SHOOT_EVERY - 0.15f) ? 1.0f
                                   : (p.timer > SHOOT_EVERY - 0.30f) ? 0.5f : 0.0f;
                drawPeashooter(canvas, cx, cy, t, recoil);
            } else {
                const float ratio = p.hp / (float)PLANTS[(int)p.type].hp;
                drawWallnut(canvas, cx, cy, ratio);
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

    for (const Zombie& z : g.zombies) drawZombie(canvas, z);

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
