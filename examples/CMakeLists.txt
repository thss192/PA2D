# 示例：每个 .cpp 编译成一个独立可执行文件
#
# 平台可用性由源码自己决定：只要 include 了 <windows.h> 就是 Windows 专属，
# 其它平台不编译。这样新增示例时不需要额外维护一份清单。
#
# 现状：
#   游戏类（用 Loop 写，各平台通用；共用 palette.h 的配色）
#     snake        贪吃蛇    —— 网格推进、方向缓冲、固定步长
#     life         生命游戏  —— 双缓冲、细胞自动机
#     flappy       像素鸟    —— 重力积分、滚动、圆与矩形碰撞
#     2048         2048      —— 把二维滑动化简成一维压缩合并
#     pong         乒乓球    —— 速度归一化（只改快慢不改角度）
#     minesweeper  扫雷      —— 鼠标边沿检测、显式栈做递归展开
#     tictactoe    井字棋    —— 连线判定枚举、简单的启发式 AI
#     tetris       俄罗斯方块 —— 用 4x4 方阵表示方块，旋转即转置
#     breakout     打砖块    —— 反弹角度由击打位置决定
#     space        太空射击  —— vector 管理生灭对象、先标记后清理
#     puzzle15     数字华容道 —— 洗牌必须用随机合法移动，保证可解
#     memory       记忆翻牌  —— 用状态机管"翻到第几张了"
#     gomoku       五子棋    —— 四方向连子判定 + 评分式 AI
#     maze         迷宫      —— DFS 生成 + BFS 求最短路
#     landing      登月舱    —— 二维受力积分 + 软着陆的三条件判定
#     sudoku       数独      —— 回溯求解，并逐步演示填数过程
#     jump         平台跳跃  —— AABB 碰撞 + 只在从上方落下时才落地
#     tower        塔防      —— 沿路点行进、射程内索敌、开火冷却
#   入门：
#     simple              基本绘图与链式调用
#   平台专属：
#     clock_demo          Win32（GetLocalTime）
#     SyncCanvas / multi_window / file_drop   多窗口与文件拖放，Windows 专属

file(GLOB EXAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

foreach(src IN LISTS EXAMPLE_SOURCES)
    get_filename_component(example_name "${src}" NAME_WE)

    # 判断示例是否依赖 Windows：
    #   - 直接 include <windows.h>（GetLocalTime / 文件拖放等）
    #   - 使用 Window 类型（协议里有声明，但非 Windows 没有实现，会链接失败）
    file(READ "${src}" _example_head LIMIT 8192)
    set(_win_only FALSE)
    if(_example_head MATCHES "#include[ \t]*[<\"]windows\\.h")
        set(_win_only TRUE)
    endif()
    # 注意：这里用的是宽松匹配（源码里出现 Window 这个词就算）。
    # 代价是「注释里提到 Window」也会被跳过，但换来的是不会漏判 ——
    # 漏判会导致 Linux 上一堆 undefined reference，更难定位。
    if(_example_head MATCHES "(^|[^A-Za-z0-9_])Window([^A-Za-z0-9_]|$)")
        set(_win_only TRUE)
    endif()

    if(_win_only AND NOT WIN32)
        message(STATUS "跳过 Windows 专属示例: ${example_name}")
        continue()
    endif()

    add_executable(example_${example_name} "${src}")
    target_link_libraries(example_${example_name} PRIVATE pa2d)
    set_target_properties(example_${example_name} PROPERTIES FOLDER "examples")
endforeach()