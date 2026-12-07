// pa2d_i.h —— 编译侧总头（i = include / internal）
//
// 头文件两层划分：
//   pa2d_i.h —— 一次拿到全部接口（含协议里不暴露的那些）。写源码树内的测试、
//               示例、或用单文件方式引用本库时用它。
//   pa2d.h   —— 对外协议，只保留使用者需要的表面，多余接口不暴露。
//
// 注意：两者对同一批类型各有一份定义，不要放进同一个编译单元。
//       库自身的实现文件也不要 include 本文件，各取所需的组件头即可
//       （例如 window.cpp 只 include window.h + canvas.h）。
#pragma once

// ======= 基础结构 =======
#include "color.h"
#include "buffer.h"
#include "buffer_blender.h"

// ======= 几何 =======
#include "geometry.h"

// ======= 算法 =======
#include "image_loader.h"
#include "draw.h"
#include "draw_text.h"
#include "style.h"

// ======= 高层 =======
#include "canvas.h"
#include "window.h"
#include "loop.h"

// ======= 版本 =======
#include "version.h"