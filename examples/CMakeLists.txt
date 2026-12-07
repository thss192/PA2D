# 示例：每个 .cpp 编译成一个独立可执行文件
#
# 说明：
# - simple / clock_demo 用 Loop 写，桌面与 Web 通用
# - SyncCanvas / multi_window / file_drop 依赖多窗口或文件拖放，属桌面专属

file(GLOB EXAMPLE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

foreach(src IN LISTS EXAMPLE_SOURCES)
    get_filename_component(example_name "${src}" NAME_WE)
    add_executable(example_${example_name} "${src}")
    target_link_libraries(example_${example_name} PRIVATE pa2d)
    set_target_properties(example_${example_name} PROPERTIES FOLDER "examples")
endforeach()