# 示例：每个 .cpp 编译成一个独立可执行文件
#
# 平台可用性由源码自己决定：只要 include 了 <windows.h> 就是 Windows 专属，
# 其它平台不编译。这样新增示例时不需要额外维护一份清单。
#
# 现状：
#   simple / pong            用 Loop 写，各平台通用（Linux 端为无窗口模式）
#   clock_demo               Win32（GetLocalTime）
#   SyncCanvas / multi_window / file_drop   多窗口与文件拖放，Windows 专属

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