cmake_minimum_required(VERSION 3.20)

project(PASDK VERSION 1.0.0 LANGUAGES CXX)

# 版本号同时用于安装包（pa2dConfigVersion.cmake）
set(PASDK_VERSION ${PROJECT_VERSION})

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)    # 静态库.lib
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 动态库.dll
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 可执行文件.exe

# 源码统一为 UTF-8（带 BOM）。MSVC 会把窄字符字面量转码成系统 ANSI（中文环境即 GBK），
# 库的文字渲染默认也按 ANSI 解析，两者一致。GCC 默认把字面量保留为 UTF-8，
# 会让演示/测试里的中文变乱码，因此显式指定执行字符集为 GBK。
if(NOT MSVC)
    add_compile_options(-fexec-charset=GBK)
endif()

# 包含子项目：

# 编译 pa2d 库
add_subdirectory ("pa2d")
# pa2d 测试程序
add_subdirectory ("tests")
# pa2d 拓展渲染
add_subdirectory ("extensions")
# 示例程序
add_subdirectory ("examples")
