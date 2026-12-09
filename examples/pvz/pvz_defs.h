#pragma once

// PA2D 示例：植物大战僵尸 —— 公共类型与常量
//
// 绘制部分在 pvz_art.h / pvz_art.cpp，游戏规则与主循环在 plants_vs_zombies.cpp。
// 这个头文件只放两边都要用的东西：尺寸常量、实体结构、Game 状态。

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

const int CARD_Y = 13;                        // 卡槽里
const int CARD_W = 62, CARD_H = 74;
const int CARD_X0 = 104;                     // 让开左边的阳光计数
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
inline float cellCX(int col) { return (float)(LAWN_X + col * CELL + CELL / 2); }
inline float cellCY(int row) { return (float)(LAWN_Y + row * CELL + CELL / 2); }

// 僵尸的「有效列」：它的中心落在哪一格
inline int zombieCol(float x) { return (int)std::floor((x - LAWN_X) / CELL); }
