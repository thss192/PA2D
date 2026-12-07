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

    file(READ "${src}" _example_head LIMIT 4096)
    if(_example_head MATCHES "#include[ \t]*[<\"]windows\\.h")
        if(NOT WIN32)
            message(STATUS "跳过 Windows 专属示例: ${example_name}")
            continue()
        endif()
    endif()

    add_executable(example_${example_name} "${src}")
    target_link_libraries(example_${example_name} PRIVATE pa2d)
    set_target_properties(example_${example_name} PROPERTIES FOLDER "examples")
endforeach()