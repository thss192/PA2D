// 植物大战僵尸 · PA2D 完整示例
//
// 这个示例比 games/ 里那些大一些，目的是展示「用 PA2D 做出一个像样的作品」
// 需要哪些东西：网格、实体列表、波次、货币、点击选取与放置、简单的 AI。
//
// 结构仍然是五段式，和别的示例一致：
//     1. 常量      2. 状态     3. 规则     4. 绘制     5. 主循环
//
// 玩法：
//     点顶部的植物卡片选中，再点草坪放下去。
//     向日葵产阳光，豌豆射手打僵尸，坚果墙挡路。
//     阳光从天上掉，点一下收进钱包。
//     僵尸走到最左边就算输；撑过全部波次就算赢。

#include <pa2d.h>
#include "palette.h"
#include "../anim.h"   // 图集播放（僵尸的 4 帧行走）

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

// ==================== 1.5 素材 ====================
//
// 真图：examples/assets/pvz/ 下的 PNG（原创美术，风格参照但非复制原游戏）。
// 一张都没加载到时，draw 里会退回几何图形，保证任何环境都能跑。
struct Art {
    Buffer sunflower, peashooter, wallnut, sun, zombieSheet;
    bool ok = false;

    static bool tryLoad(Buffer& b, const char* dir, const char* file);
    void load(const char* dir);
};

bool Art::tryLoad(Buffer& b, const char* dir, const char* file) {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/%s", dir, file);
    if (loadImage(b, path)) return true;
    return loadImage(b, file);          // Web 端素材按文件名登记
}

void Art::load(const char* dir) {
    const bool a = tryLoad(sunflower,   dir, "sunflower.png");
    const bool b = tryLoad(peashooter,  dir, "peashooter.png");
    const bool c = tryLoad(wallnut,     dir, "wallnut.png");
    const bool d = tryLoad(sun,         dir, "sun.png");
    const bool e = tryLoad(zombieSheet, dir, "zombie_walk.png");
    ok = a && b && c && d && e;
}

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

// 贴一张素材：以 (cx, cy) 为中心。素材尺寸各异，所以按各自的半宽高偏移。
void blitCentered(Canvas& canvas, const Buffer& b, float cx, float cy) {
    if (!b.color) return;
    demo::blitFrame(canvas, b, 0, 0, b.width, b.height,
                    (int)(cx - b.width / 2.0f), (int)(cy - b.height / 2.0f), 1);
}

void drawPlant(Canvas& canvas, const Plant& p, const Art& art) {
    const float cx = cellCX(p.col), cy = cellCY(p.row);
    const PlantInfo& info = PLANTS[(int)p.type];

    // 优先用真图；没素材时退回几何图形，保证任何环境都能跑
    const Buffer* sprite = nullptr;
    if (art.ok) {
        if (p.type == PlantType::Sunflower)       sprite = &art.sunflower;
        else if (p.type == PlantType::Peashooter) sprite = &art.peashooter;
        else                                      sprite = &art.wallnut;
    }

    if (sprite) {
        // 图比格子略大一点，视觉上更饱满；底部对齐格子的下沿
        blitCentered(canvas, *sprite, cx, cy - 2.0f);
    } else if (p.type == PlantType::Sunflower) {
        canvas.circle(cx, cy, 26.0f, Style().fill(info.color));
        for (int i = 0; i < 8; ++i) {
            float a = (float)i * 3.14159265f / 4.0f;
            canvas.circle(cx + std::cos(a) * 20.0f, cy + std::sin(a) * 20.0f,
                          7.0f, Style().fill(info.color));
        }
        canvas.circle(cx, cy, 13.0f, Style().fill(pal::bg));
    } else if (p.type == PlantType::Peashooter) {
        canvas.circle(cx, cy, 26.0f, Style().fill(info.color));
        canvas.rect(cx + 12.0f, cy - 9.0f, 24.0f, 18.0f, Style().fill(pal::playerLit).radius(9.0f));
        canvas.circle(cx + 32.0f, cy, 9.0f, Style().fill(pal::playerLit));
    } else {
        canvas.rect(cx - 22.0f, cy - 24.0f, 44.0f, 48.0f,
                    Style().fill(info.color).radius(14.0f));
    }

    // 血条：只在受伤后显示，平时不打扰
    if (p.hp < (float)info.hp) {
        const float ratio = p.hp / (float)info.hp;
        canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f, 5.0f, Style().fill(pal::faint));
        canvas.rect(cx - 22.0f, cy + 30.0f, 44.0f * ratio, 5.0f, Style().fill(pal::target));
    }
}

void drawZombie(Canvas& canvas, const Zombie& z, const Art& art) {
    const float cx = z.x;
    const float cy = cellCY(z.row);

    if (art.ok && art.zombieSheet.color) {
        // 4 帧行走图集：每帧 56x80。相位取自僵尸自己，所以一群僵尸不会同步迈步。
        demo::Animation walk;
        walk.frames = 4;
        walk.fps = 6.0f;
        walk.time = z.phase;

        const int fw = art.zombieSheet.width / 4;
        const int fh = art.zombieSheet.height;
        demo::blitFrame(canvas, art.zombieSheet, walk.frame() * fw, 0, fw, fh,
                        (int)(cx - fw / 2.0f), (int)(cy - fh / 2.0f - 6.0f), 1);
    } else {
        // 没素材时的几何版：粉色 = 危险
        canvas.rect(cx - 14.0f, cy - 12.0f, 28.0f, 36.0f, Style().fill(pal::target).radius(10.0f));
        canvas.circle(cx, cy - 22.0f, 13.0f, Style().fill(pal::target));
        canvas.circle(cx - 5.0f, cy - 24.0f, 3.0f, Style().fill(pal::bg));
        canvas.circle(cx + 4.0f, cy - 24.0f, 3.0f, Style().fill(pal::bg));
    }

    // 血条
    if (z.hp < (float)ZOMBIE_HP) {
        const float ratio = std::max(0.0f, z.hp / (float)ZOMBIE_HP);
        canvas.rect(cx - 16.0f, cy - 46.0f, 32.0f, 4.0f, Style().fill(pal::faint));
        canvas.rect(cx - 16.0f, cy - 46.0f, 32.0f * ratio, 4.0f, Style().fill(pal::player));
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

        // 卡片底：选中时高亮边框，不可用时压暗
        Style card = Style().fill(pal::raised).radius(10.0f);
        if (chosen) card = card.stroke(pal::playerLit).width(2.5f);

        canvas.rect(x, (float)CARD_Y, (float)CARD_W, (float)CARD_H, card);

        // 植物图标
        uint32_t iconColor = usable ? info.color : pal::faint;
        canvas.circle(x + CARD_W / 2, CARD_Y + 32.0f, 18.0f, Style().fill(iconColor));

        // 名字与价格
        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 62, info.name, 13,
                            usable ? pal::text : pal::faint);

        char cost[16];
        std::snprintf(cost, sizeof(cost), "%d", info.cost);
        canvas.textCentered((int)(x + CARD_W / 2), CARD_Y + 80, cost, 14,
                            affordable ? pal::reward : pal::faint);

        // 冷却：用一条自下而上的遮罩表示还剩多久
        if (!ready) {
            const float ratio = g.cardCd[i] / info.cooldown;
            const float hgt = (float)CARD_H * ratio;
            canvas.rect(x, CARD_Y, (float)CARD_W, hgt, Style().fill(pal::faint).radius(10.0f));
        }
    }
}

void draw(Canvas& canvas, const Game& g, const Art& art) {
    canvas.clear(pal::bg);

    // 顶栏
    canvas.rect(0, 0, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
    canvas.text(24, 16, "植物大战僵尸", 24, pal::text, FontStyle::Bold);

    // 阳光数量：黄色 + 一个小圆，和天上掉的阳光呼应
    canvas.circle(430.0f, 27.0f, 11.0f, Style().fill(pal::reward));
    char sunText[32];
    std::snprintf(sunText, sizeof(sunText), "%d", g.sun);
    canvas.text(448, 16, sunText, 24, pal::reward, FontStyle::Bold);

    // 关卡进度
    char waveText[64];
    std::snprintf(waveText, sizeof(waveText), "已消灭 %d / %d", g.killed,
                  ZOMBIE_WAVES * ZOMBIE_PER_WAVE);
    canvas.text(586, 20, waveText, 15, pal::dim);

    drawLawn(canvas);
    drawCards(canvas, g);

    // 植物
    for (int r = 0; r < ROWS; ++r)
        for (int c = 0; c < COLS; ++c)
            if (g.occupied[r][c]) drawPlant(canvas, g.grid[r][c], art);

    // 豌豆
    for (const Pea& p : g.peas)
        canvas.circle(p.x, cellCY(p.row) - 6.0f, 6.0f, Style().fill(pal::playerLit));

    // 僵尸
    for (const Zombie& z : g.zombies) drawZombie(canvas, z, art);

    // 阳光
    // 阳光画成实心金币：外圈黄、内圈亮。
    // 向日葵是「黄色圆环」，两者形状必须一眼分开 —— 否则玩家会把植物当成阳光去点。
    for (const Sun& s : g.suns) {
        if (art.ok && art.sun.color) {
            blitCentered(canvas, art.sun, s.x, s.y);
        } else {
            canvas.circle(s.x, s.y, 17.0f, Style().fill(pal::reward));
            canvas.circle(s.x - 4.0f, s.y - 4.0f, 8.0f, Style().fill(pal::text));
        }
    }

    // 底部提示
    if (g.selected >= 0) {
        char tip[96];
        std::snprintf(tip, sizeof(tip), "点击草坪放下 %s（再点一次卡片可取消）",
                      PLANTS[g.selected].name);
        canvas.textCentered(W / 2, CARD_Y + CARD_H + 18, tip, 14, pal::playerLit);
    } else {
        canvas.textCentered(W / 2, CARD_Y + CARD_H + 18,
                            "点卡片选植物，点草坪种下去；天上掉的阳光点一下收走", 14, pal::dim);
    }

    // 结束状态：盖一层半透明，避免玩家没注意到
    if (g.lost || g.won) {
        canvas.rect(0, 0, (float)W, (float)H, Style().fill(0xC0000000));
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


    // 素材：examples/assets/pvz 下的 PNG。
    // CMake 会把源码树位置传成 PA2D_ASSETS_DIR；Web 端素材按文件名登记，
    // Art::tryLoad 的兜底分支会按裸文件名再试一次。
    Art art;
#ifdef PA2D_ASSETS_DIR
    art.load(PA2D_ASSETS_DIR "/pvz");
#else
    art.load("examples/assets/pvz");
#endif
    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        if (in.keyPressed(0x52)) g.reset();   // R

        update(g, dt, in);
        draw(canvas, g, art);
        loop.present(canvas);
    }
    return 0;
}
