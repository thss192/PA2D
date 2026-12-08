// 示例共用的配色与版面常量
//
// 取自 Catppuccin Mocha。所有示例引用同一份，看起来才像一个系列。
//
// 用色规矩（参考 Apple HIG：一个颜色只表示一件事）：
//     绿  —— 玩家、可控制的东西
//     粉  —— 目标、危险、失败
//     黄  —— 得分、强调
//     灰  —— 信息、辅助文字
//
// 明度是一条阶梯：bg 最深，surface 次之，line 只比 bg 亮一档（交代对位但不抢），
// 内容跳到高亮。想加新颜色时，先在这条阶梯上找位置，而不是随手挑一个。
#pragma once

#include <cstdint>

namespace pal {

    // ---------------- 底色与层次 ----------------
    constexpr uint32_t bg = 0xFF1E1E2E;       // 场景底色
    constexpr uint32_t surface = 0xFF181825;  // 顶栏、面板
    constexpr uint32_t line = 0xFF2A2B3C;     // 网格线、分隔线
    constexpr uint32_t raised = 0xFF313244;   // 浮起的块（棋盘格、砖块底色）

    // ---------------- 内容 ----------------
    constexpr uint32_t player = 0xFFA6E3A1;   // 玩家主色（绿）
    constexpr uint32_t playerLit = 0xFFC9F0C4;// 玩家高亮（头部、激活态）
    constexpr uint32_t target = 0xFFF38BA8;   // 目标 / 危险（粉）
    constexpr uint32_t reward = 0xFFF9E2AF;   // 奖励 / 得分（黄）
    constexpr uint32_t info = 0xFF89B4FA;     // 提示 / 次要对象（蓝）
    constexpr uint32_t extra = 0xFFCBA6F7;    // 备用点缀（紫）

    // ---------------- 文字 ----------------
    constexpr uint32_t text = 0xFFCDD6F4;     // 主文字
    constexpr uint32_t dim = 0xFF6C7086;      // 次要文字、说明
    constexpr uint32_t faint = 0xFF45475A;    // 极弱文字、禁用态

    // ---------------- 常用版式 ----------------
    constexpr int headerHeight = 56;          // 顶部信息栏高度

} // namespace pal