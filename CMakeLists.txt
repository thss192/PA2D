cmake_minimum_required(VERSION 3.20)

project(PASDK VERSION 1.0.0 LANGUAGES CXX)

# 版本号同时用于安装包（pa2dConfigVersion.cmake）
set(PASDK_VERSION ${PROJECT_VERSION})

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)    # 静态库.lib
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 动态库.dll
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 可执行文件.exe

# 包含子项目：

# 编译 pa2d 库
add_subdirectory ("pa2d")
# pa2d 测试程序
add_subdirectory ("tests")
# pa2d 拓展渲染
add_subdirectory ("extensions")
