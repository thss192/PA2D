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
// ---- 逐像素造型：用有符号距离场（SDF）自己画形状 ----
//
// 库里的 circle/ellipse 能画标准椭圆且有抗锯齿，但仅此而已。
// 「花瓣」「叶子」「手臂」这类有机形状用椭圆拼，边缘是硬的、形状是死的。
//
// Canvas::getBuffer() 给了像素级访问，所以这里自己算：
//   每个像素求出「到形状边界的距离 d」，
//   覆盖率 = clamp(0.5 - d)：d<0 在内部、d>0 在外部，中间 1px 过渡 —— 这就是抗锯齿
//   描边 = 先用 +strokeW 把同一个形状画大一圈（描边色），再把本体盖上去
//
// 好处：
//   1. 任何形状都能画，只要写得出距离函数
//   2. 边缘是真的平滑，不是叠出来的锯齿
//   3. 颜色可以按位置算 —— 径向渐变、rim light 都是顺手的事

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// 旋转椭圆的近似距离（负值在内）
inline float sdEllipse(float px, float py, float cx, float cy,
                       float rx, float ry, float ang) {
    const float c = std::cos(ang), s = std::sin(ang);
    const float dx = px - cx, dy = py - cy;
    const float u = dx * c + dy * s;
    const float v = -dx * s + dy * c;
    const float kx = u / rx, ky = v / ry;
    const float k = std::sqrt(kx * kx + ky * ky);
    return (k - 1.0f) * std::min(rx, ry);
}

// 线段的距离（负值在内）
inline float sdSegment(float px, float py, float ax, float ay, float bx, float by) {
    const float vx = bx - ax, vy = by - ay;
    const float wx = px - ax, wy = py - ay;
    const float len2 = vx * vx + vy * vy;
    float t = 0.0f;
    if (len2 > 1e-6f) t = clamp01((wx * vx + wy * vy) / len2);
    const float dx = wx - vx * t, dy = wy - vy * t;
    return std::sqrt(dx * dx + dy * dy);
}

// 圆角矩形的距离（负值在内）
inline float sdRoundBox(float px, float py, float cx, float cy,
                        float hw, float hh, float r) {
    const float dx = std::fabs(px - cx) - (hw - r);
    const float dy = std::fabs(py - cy) - (hh - r);
    const float ax = std::max(dx, 0.0f), ay = std::max(dy, 0.0f);
    return std::sqrt(ax * ax + ay * ay) + std::min(std::max(dx, dy), 0.0f) - r;
}

// 通用填充：dist 给出距离，col 给出该点颜色，grow 把形状外扩（描边用）
template <class DistFn, class ColorFn>
void fillSDF(Canvas& canvas, float bx0, float by0, float bx1, float by1,
             DistFn dist, ColorFn col, float grow) {
    Buffer& buf = canvas.getBuffer();
    const int x0 = std::max(0, (int)std::floor(bx0));
    const int y0 = std::max(0, (int)std::floor(by0));
    const int x1 = std::min(buf.width - 1, (int)std::ceil(bx1));
    const int y1 = std::min(buf.height - 1, (int)std::ceil(by1));

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float px = (float)x + 0.5f, py = (float)y + 0.5f;
            const float d = dist(px, py) - grow;
            const float cov = clamp01(0.5f - d);
            if (cov <= 0.002f) continue;

            const Color src = col(px, py);
            const int a = (int)(src.a * cov);
            if (a <= 0) continue;

            Color& dst = buf.color[(std::size_t)y * buf.width + x];
            const int inv = 255 - a;
            dst.r = (std::uint8_t)((src.r * a + dst.r * inv) / 255);
            dst.g = (std::uint8_t)((src.g * a + dst.g * inv) / 255);
            dst.b = (std::uint8_t)((src.b * a + dst.b * inv) / 255);
            dst.a = 255;
        }
    }
}

// 常用封装：带描边的椭圆
void blob(Canvas& canvas, float cx, float cy, float rx, float ry, float ang,
          const Color& fill, const Color& stroke, float sw) {
    const float ext = std::max(rx, ry) + sw + 2.0f;
    auto d = [=](float x, float y) { return sdEllipse(x, y, cx, cy, rx, ry, ang); };
    if (sw > 0.0f) fillSDF(canvas, cx - ext, cy - ext, cx + ext, cy + ext,
                           d, [&](float, float) { return stroke; }, sw);
    fillSDF(canvas, cx - ext, cy - ext, cx + ext, cy + ext,
            d, [&](float, float) { return fill; }, 0.0f);
}

// 带描边的胶囊（肢体、茎、手指都用它）
void capsule(Canvas& canvas, float ax, float ay, float bx, float by, float r,
             const Color& fill, const Color& stroke, float sw) {
    const float ext = r + sw + 2.0f;
    auto d = [=](float x, float y) { return sdSegment(x, y, ax, ay, bx, by) - r; };
    const float x0 = std::min(ax, bx) - ext, x1 = std::max(ax, bx) + ext;
    const float y0 = std::min(ay, by) - ext, y1 = std::max(ay, by) + ext;
    if (sw > 0.0f) fillSDF(canvas, x0, y0, x1, y1, d, [&](float, float) { return stroke; }, sw);
    fillSDF(canvas, x0, y0, x1, y1, d, [&](float, float) { return fill; }, 0.0f);
}

// 球体：径向渐变 + 左上高光 + 右下暗部，模拟固定光源
void sphere(Canvas& canvas, float cx, float cy, float r,
            const Color& base, const Color& stroke, float sw) {
    const float lx = cx - r * 0.34f, ly = cy - r * 0.36f;
    auto d = [=](float x, float y) { return sdEllipse(x, y, cx, cy, r, r, 0.0f); };
    auto col = [&](float x, float y) {
        const float dx = x - lx, dy = y - ly;
        const float dist = std::sqrt(dx * dx + dy * dy) / (r * 1.6f);
        // 离光源越近越亮；远端压暗
        const float k = clamp01(1.0f - dist);
        Color c = lift(base, 0.42f * k);
        c = shade(c, 0.20f * clamp01(1.0f - k));
        // 最亮的一点
        if (dist < 0.22f) c = lift(base, 0.55f);
        return c;
    };
    const float ext = r + sw + 2.0f;
    if (sw > 0.0f) fillSDF(canvas, cx - ext, cy - ext, cx + ext, cy + ext,
                           d, [&](float, float) { return stroke; }, sw);
    fillSDF(canvas, cx - ext, cy - ext, cx + ext, cy + ext, d, col, 0.0f);
}

// 眼睛：黑瞳 + 两个高光。闭眼画成一条压扁的胶囊弧
void eye(Canvas& canvas, float x, float y, float r, bool blink) {
    if (blink) {
        capsule(canvas, x - r * 1.05f, y, x + r * 1.05f, y, r * 0.34f,
                rgb(48, 38, 34), rgb(0, 0, 0, 0), 0.0f);
        return;
    }
    blob(canvas, x, y, r, r * 1.12f, 0.0f, rgb(48, 38, 34), rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, x - r * 0.30f, y - r * 0.36f, r * 0.42f, r * 0.40f, 0.0f,
         rgb(255, 255, 255), rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, x + r * 0.30f, y + r * 0.30f, r * 0.19f, r * 0.18f, 0.0f,
         rgb(255, 255, 255, 210), rgb(0, 0, 0, 0), 0.0f);
}

void eyes(Canvas& canvas, float cx, float cy, float gap, float r, bool blink) {
    eye(canvas, cx - gap, cy, r, blink);
    eye(canvas, cx + gap, cy, r, blink);
}

void blush(Canvas& canvas, float cx, float cy, float gap, float rx, float ry) {
    for (int s = -1; s <= 1; s += 2)
        blob(canvas, cx + s * gap, cy, rx, ry, 0.0f, rgb(255, 150, 160, 90),
             rgb(0, 0, 0, 0), 0.0f);
}

void softShadow(Canvas& canvas, float cx, float cy, float rx, float ry) {
    blob(canvas, cx, cy, rx, ry, 0.0f, rgb(0, 0, 0, 46), rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, cx, cy, rx * 0.76f, ry * 0.76f, 0.0f, rgb(0, 0, 0, 40), rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, cx, cy, rx * 0.52f, ry * 0.52f, 0.0f, rgb(0, 0, 0, 38), rgb(0, 0, 0, 0), 0.0f);
}

bool blinking(float t, float phase, float period = 3.6f) {
    const float x = std::fmod(t + phase, period);
    return x < 0.11f;
}

// 向日葵：花瓣用逐像素椭圆画，所以可以有厚度和渐变
void drawSunflower(Canvas& canvas, float cx, float cy, float t) {
    const Color petalOut = rgb(255, 198, 66);
    const Color petalIn  = rgb(255, 232, 128);
    const Color face     = rgb(226, 168, 100);
    const Color faceEdge = rgb(168, 112, 62);

    softShadow(canvas, cx, cy + 28.0f, 40.0f, 10.0f);

    // 茎和叶
    capsule(canvas, cx, cy + 12.0f, cx - 1.0f, cy + 29.0f, 3.5f,
            rgb(96, 158, 88), rgb(64, 112, 62), 1.4f);
    blob(canvas, cx - 15.0f, cy + 22.0f, 10.0f, 5.5f, -0.32f,
         rgb(126, 194, 110), rgb(78, 134, 74), 1.4f);
    blob(canvas, cx + 15.0f, cy + 25.0f, 9.0f, 5.0f, 0.28f,
         rgb(126, 194, 110), rgb(78, 134, 74), 1.4f);

    const float bob = std::sin(t * 1.8f) * 1.2f;
    const float fy = cy + bob;
    const float sway = std::sin(t * 1.6f) * 0.05f;

    // 花瓣：两层，每片都是带描边的椭圆
    for (int layer = 0; layer < 2; ++layer) {
        const int count = 12;
        const float radius = (layer == 0) ? 21.0f : 16.5f;
        const float pw = (layer == 0) ? 8.6f : 7.4f;
        const float ph = (layer == 0) ? 11.5f : 9.8f;
        for (int i = 0; i < count; ++i) {
            const float a = (float)i * 6.2831853f / count + layer * 0.28f + sway;
            const float px = cx + std::cos(a) * radius;
            const float py = fy + std::sin(a) * radius * 0.94f;
            const Color c = (layer == 0) ? petalOut : petalIn;
            blob(canvas, px, py, pw, ph, a, c, rgb(206, 146, 44), 0.9f);
        }
    }

    // 脸：球体渐变
    sphere(canvas, cx, fy, 14.5f, face, faceEdge, 1.8f);

    // 五官
    eyes(canvas, cx, fy - 2.0f, 6.2f, 3.7f, blinking(t, cx * 0.013f));
    blush(canvas, cx, fy + 4.6f, 10.0f, 4.6f, 2.9f);
    // 微笑：一段压扁的胶囊
    capsule(canvas, cx - 4.0f, fy + 7.2f, cx + 4.0f, fy + 7.2f, 1.6f,
            rgb(72, 46, 34), rgb(0, 0, 0, 0), 0.0f);
}

// 豌豆射手：球头 + 渐变 + 炮管
void drawPeashooter(Canvas& canvas, float cx, float cy, float t, float recoil) {
    const Color body = rgb(146, 220, 120);
    const Color edge = rgb(84, 150, 74);

    softShadow(canvas, cx, cy + 29.0f, 36.0f, 9.5f);

    capsule(canvas, cx - 1.0f, cy + 12.0f, cx - 2.0f, cy + 30.0f, 3.5f,
            rgb(92, 158, 82), rgb(60, 112, 58), 1.4f);
    blob(canvas, cx - 15.0f, cy + 25.0f, 9.0f, 5.0f, -0.32f,
         rgb(126, 194, 110), edge, 1.3f);
    blob(canvas, cx + 14.0f, cy + 27.0f, 8.0f, 4.6f, 0.28f,
         rgb(126, 194, 110), edge, 1.3f);

    const float breathe = 1.0f + std::sin(t * 2.4f) * 0.025f;
    const float r = 18.0f * breathe;
    const float hy = cy - 5.0f;

    // 炮管：胶囊 + 管口
    const float bx0 = cx + r * 0.45f - recoil * 4.0f;
    const float bx1 = bx0 + 17.0f;
    capsule(canvas, bx0, hy + 1.0f, bx1, hy + 1.0f, 7.4f, body, edge, 1.6f);
    blob(canvas, bx1, hy + 1.0f, 7.2f, 7.2f, 0.0f, edge, rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, bx1, hy + 1.0f, 4.4f, 4.4f, 0.0f, rgb(58, 96, 54), rgb(0, 0, 0, 0), 0.0f);

    // 头
    sphere(canvas, cx, hy, r, body, edge, 1.9f);

    // 五官
    eyes(canvas, cx + 1.0f, hy - 3.0f, 6.4f, 4.2f, blinking(t, cx * 0.017f));
    blush(canvas, cx, hy + 5.0f, 11.5f, 4.8f, 2.8f);

    if (recoil > 0.5f) {
        blob(canvas, bx1, hy + 1.0f, 9.0f, 9.0f, 0.0f, rgb(255, 255, 200, 90),
             rgb(0, 0, 0, 0), 0.0f);
    }
}

// 坚果墙：圆角 + 渐变 + 裂纹
void drawWallnut(Canvas& canvas, float cx, float cy, float hpRatio, float t) {
    const Color body = rgb(234, 190, 132);
    const Color edge = rgb(158, 108, 60);

    softShadow(canvas, cx, cy + 29.0f, 38.0f, 10.0f);

    // 本体：圆角矩形 + 左上亮右下暗
    auto d = [=](float x, float y) { return sdRoundBox(x, y, cx, cy - 1.0f, 21.0f, 28.0f, 20.0f); };
    auto col = [&](float x, float y) {
        const float k = clamp01(1.0f - (std::sqrt((x - (cx - 8)) * (x - (cx - 8)) +
                                                (y - (cy - 12)) * (y - (cy - 12))) / 42.0f));
        Color c = lift(body, 0.26f * k);
        return shade(c, 0.16f * clamp01(1.0f - k));
    };
    fillSDF(canvas, cx - 30.0f, cy - 36.0f, cx + 30.0f, cy + 36.0f,
            d, [&](float, float) { return edge; }, 2.0f);
    fillSDF(canvas, cx - 30.0f, cy - 36.0f, cx + 30.0f, cy + 36.0f, d, col, 0.0f);

    // 裂纹：绕开五官，只走边缘
    if (hpRatio < 0.66f) {
        capsule(canvas, cx + 14.0f, cy - 20.0f, cx + 11.0f, cy - 11.0f, 1.0f,
                edge, rgb(0, 0, 0, 0), 0.0f);
        capsule(canvas, cx + 11.0f, cy - 11.0f, cx + 15.0f, cy - 5.0f, 1.0f,
                edge, rgb(0, 0, 0, 0), 0.0f);
    }
    if (hpRatio < 0.33f) {
        capsule(canvas, cx - 16.0f, cy + 4.0f, cx - 12.0f, cy + 14.0f, 1.0f,
                edge, rgb(0, 0, 0, 0), 0.0f);
        capsule(canvas, cx - 12.0f, cy + 14.0f, cx - 17.0f, cy + 21.0f, 1.0f,
                edge, rgb(0, 0, 0, 0), 0.0f);
    }

    eyes(canvas, cx, cy - 3.0f, 7.0f, 4.4f, blinking(t, cx * 0.011f));
    blush(canvas, cx, cy + 4.0f, 12.0f, 5.0f, 3.0f);
    capsule(canvas, cx - 4.0f, cy + 8.5f, cx + 4.0f, cy + 8.5f, 1.5f,
            rgb(150, 96, 52), rgb(0, 0, 0, 0), 0.0f);
}

// 僵尸：头、躯干、四肢全部用距离场画，所以是圆润的有机形状
void drawZombie(Canvas& canvas, const Zombie& z, float cy) {
    const Color skin   = rgb(178, 208, 168);
    const Color skinD  = rgb(126, 160, 118);
    const Color shirt  = rgb(112, 124, 160);
    const Color shirtD = rgb(74, 84, 116);
    const Color pants  = rgb(92, 90, 112);
    const Color hair   = rgb(96, 82, 68);

    const float cx = z.x;
    const float ph = z.phase * 5.0f;
    const float stride = std::sin(ph) * 7.0f;
    const float bob = std::fabs(std::sin(ph)) * 1.5f;

    softShadow(canvas, cx, cy + 33.0f, 30.0f, 9.0f);

    const float headR = 15.0f;
    const float headY = cy - 17.0f - bob;
    const float bodyTop = headY + headR - 4.0f;
    const float hipY = bodyTop + 21.0f;

    // 腿：胶囊，两腿向两侧分开
    for (int side = -1; side <= 1; side += 2) {
        const float hx = cx + side * 7.0f;
        const float kx = hx + side * stride;
        capsule(canvas, hx, hipY, kx, hipY + 12.0f, 4.6f, pants, shade(pants, 0.35f), 1.2f);
        blob(canvas, kx + 1.0f, hipY + 13.5f, 7.0f, 3.6f, 0.0f,
             rgb(62, 58, 72), rgb(0, 0, 0, 0), 0.0f);
    }

    // 躯干：圆角梯形（用圆角框近似，稍作横向压缩）
    auto td = [=](float x, float y) {
        return sdRoundBox(x, y, cx, (bodyTop + hipY) / 2.0f, 13.0f, (hipY - bodyTop) / 2.0f + 2.0f, 7.5f);
    };
    fillSDF(canvas, cx - 20.0f, bodyTop - 6.0f, cx + 20.0f, hipY + 6.0f,
            td, [&](float, float) { return shirtD; }, 1.8f);
    fillSDF(canvas, cx - 20.0f, bodyTop - 6.0f, cx + 20.0f, hipY + 6.0f,
            td, [&](float x, float y) {
                return lift(shirt, 0.12f * clamp01(1.0f - (std::fabs(x - cx) + std::fabs(y - bodyTop)) / 40.0f));
            }, 0.0f);

    // 破口
    blob(canvas, cx - 2.0f, hipY - 9.0f, 5.0f, 6.0f, 0.4f, skinD, rgb(0, 0, 0, 0), 0.0f);

    // 手臂：前伸（朝左，和行走方向一致）。一条胶囊 + 一只手掌，别叠太多层，
    // 否则几段圆头连在一起会糊成一团。
    for (int i = 0; i < 2; ++i) {
        const float sy2 = bodyTop + 7.0f + i * 9.0f;
        const float hx2 = cx - 11.0f;
        const float px2 = cx - 28.0f;
        capsule(canvas, hx2, sy2, px2, sy2 + 1.0f, 3.0f, skin, skinD, 1.1f);
        blob(canvas, px2 - 1.0f, sy2 + 1.5f, 4.2f, 3.8f, -0.25f, skin, skinD, 1.1f);
    }

    // 头
    sphere(canvas, cx, headY, headR, skin, skinD, 1.8f);

    // 呆毛：三根细胶囊
    for (int i = -1; i <= 1; ++i) {
        const float hx = cx + i * 5.0f;
        capsule(canvas, hx, headY - headR + 2.0f, hx + i * 2.5f, headY - headR - 6.0f,
                1.2f, hair, rgb(0, 0, 0, 0), 0.0f);
    }

    eyes(canvas, cx, headY - 1.0f, 6.0f, 4.0f, blinking(z.phase * 6.0f, cx * 0.019f));
    blush(canvas, cx, headY + 5.4f, 9.2f, 4.2f, 2.6f);

    // 嘴：一颗小牙
    blob(canvas, cx, headY + 8.8f, 4.6f, 2.4f, 0.0f, rgb(58, 42, 40), rgb(0, 0, 0, 0), 0.0f);
    blob(canvas, cx - 1.4f, headY + 8.4f, 1.4f, 1.6f, 0.0f, rgb(244, 240, 220), rgb(0, 0, 0, 0), 0.0f);
}

// 阳光：多层光晕 + 亮核
void drawSunToken(Canvas& canvas, float x, float y, float t) {
    const float pulse = 1.0f + std::sin(t * 3.0f) * 0.07f;
    const float r = 12.0f * pulse;

    for (int i = 5; i >= 1; --i) {
        const float k = (float)i / 5.0f;
        blob(canvas, x, y, r * (1.0f + k * 0.9f), r * (1.0f + k * 0.9f), 0.0f,
             rgb(255, 222, 120, (int)(26 * (1.0f - k) + 14)), rgb(0, 0, 0, 0), 0.0f);
    }
    sphere(canvas, x, y, r, rgb(255, 226, 132), rgb(238, 190, 76), 1.5f);
    blob(canvas, x - r * 0.3f, y - r * 0.34f, r * 0.30f, r * 0.28f, 0.0f,
         rgb(255, 255, 250), rgb(0, 0, 0, 0), 0.0f);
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
        // 骷髅
        canvas.circle(MON_CX, MON_CY - MON_H / 2 + 16.0f, 26.0f, Style().fill(rgb(210, 212, 218)));
        canvas.ellipse(MON_CX, MON_CY - MON_H / 2 + 34.0f, 30.0f, 16.0f,
                       Style().fill(rgb(210, 212, 218)));
        canvas.circle(MON_CX - 10.0f, MON_CY - MON_H / 2 + 14.0f, 7.0f, Style().fill(rgb(52, 54, 64)));
        canvas.circle(MON_CX + 10.0f, MON_CY - MON_H / 2 + 14.0f, 7.0f, Style().fill(rgb(52, 54, 64)));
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

void drawLawnTombstones(Canvas& canvas) {
    for (int i = 0; i < 3; ++i) {
        const float bx = (float)(LAWN_X + LAWN_W) + 26.0f;
        const float by = (float)(LAWN_Y + 60 + i * 118);
        drawTombstone(canvas, bx, by, 34.0f, 54.0f, false);
    }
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

    // 经典版布局：天空+栅栏 → 泥地 → 草坪 → 砖路 → 木框卡槽 → 菜单 → 关卡条
    drawTopFence(canvas);
    drawLawnGround(canvas);
    drawLawn(canvas, t);
    drawLawnTombstones(canvas);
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
