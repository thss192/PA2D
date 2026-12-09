# 示例：每个 .cpp 编译成一个独立可执行文件
#
# 平台可用性由源码自己决定：只要 include 了 <windows.h> 就是 Windows 专属，
# 其它平台不编译。这样新增示例时不需要额外维护一份清单。
#
# 目录结构：
#   basics/   基础用法（simple、clock_demo、多窗口、文件拖放 …）
#   games/    18 个小游戏，每个只讲一个技术点，共用 palette.h 的配色
#              snake 贪吃蛇 / life 生命游戏 / flappy 像素鸟 / 2048 / pong 乒乓球
#              minesweeper 扫雷 / tictactoe 井字棋 / tetris 俄罗斯方块 / breakout 打砖块
#              space 太空射击 / puzzle15 数字华容道 / memory 记忆翻牌 / gomoku 五子棋
#              maze 迷宫 / landing 登月舱 / sudoku 数独 / jump 平台跳跃 / tower 塔防
#   pvz/      完整一点的作品：植物大战僵尸（网格 + 实体列表 + 波次 + 货币）
#   quickstart/ 不是示例目标：给用户拷走当起点的最小工程
# 注意：目标名 = example_<文件名去扩展名>。改文件名等于改目标名，
# 别人已有的构建目录里那个目标就消失了，会报 "unknown target"。
# 要给示例改名时，记得同时考虑这个影响（或者干脆别改）。
file(GLOB EXAMPLE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/basics/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/games/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/pvz/*.cpp")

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

    # 示例可以有子目录放实现文件（例如 pvz/art/*.cpp）：
    # 同一个示例的所有源文件编进一个可执行文件，不各自成目标。
    get_filename_component(_example_dir "${src}" DIRECTORY)
    file(GLOB _example_extra CONFIGURE_DEPENDS "${_example_dir}/*/*.cpp")

    add_executable(example_${example_name} "${src}" ${_example_extra})
    target_link_libraries(example_${example_name} PRIVATE pa2d)
    # palette.h 在 examples/ 根下，示例分到了子目录，所以要把根加进 include 路径
    target_include_directories(example_${example_name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    # 素材目录：示例可以从这里读 PNG（loadImage 的候选路径之一）
    target_compile_definitions(example_${example_name} PRIVATE
        PA2D_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    set_target_properties(example_${example_name} PROPERTIES FOLDER "examples")
endforeach()