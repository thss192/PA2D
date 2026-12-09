cmake_minimum_required(VERSION 3.20)

# 这个仓库既能独立构建，也能被别人的工程用 add_subdirectory / FetchContent 直接拉进去。
# 两种情况下的默认行为不同：作为子项目时不应该往用户的构建目录里塞产物，
# 也不应该顺手把 18 个示例和测试全编一遍。
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(PA2D_IS_TOP_LEVEL ON)
else()
    set(PA2D_IS_TOP_LEVEL OFF)
endif()

project(PASDK VERSION 1.0.0 LANGUAGES CXX)

# 版本号同时用于安装包（pa2dConfigVersion.cmake）
set(PASDK_VERSION ${PROJECT_VERSION})

# 输出目录只在独立构建时重定向；被当子项目时用默认位置，
# 免得把 lib/ bin/ 写进用户的构建目录。
if(PA2D_IS_TOP_LEVEL)
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)    # 静态库.lib
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 动态库.dll
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)    # 可执行文件.exe
endif()

# 统一 C++ 标准。此前没有声明，导致 MSVC 按默认的 C++14 编译，
# 而 GCC 新版默认就是 C++17 —— 于是 std::clamp 这类 C++17 设施
# 只在 MSVC 下报错，跨编译器行为不一致。
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 执行字符集（窄字符串字面量在运行时的编码）：
#   Windows + 非 MSVC（MinGW）→ GBK。MSVC 本就会把字面量转成系统 ANSI（中文即 GBK），
#     库在 Windows 上的默认文字编码也是 ANSI，两边一致。
#   Linux / macOS → 保持 UTF-8（GCC/Clang 的默认）。这两个平台的默认文字编码
#     同样是 UTF-8，不需转码；反过来若强制 GBK，源码里的中文会与解码方式错位。
#   顺带：Apple Clang 对 -fexec-charset=GBK 支持有限，Linux/macOS 上本来就不该传。
if(NOT MSVC AND WIN32)
    add_compile_options(-fexec-charset=GBK)
endif()

# 配置阶段校验编码：.h/.cpp 必须是 UTF-8 with BOM。
# MSVC 会按系统代码页（中文环境 = GBK）解析没有 BOM 的文件，中文注释的尾字节
# 会把后面的换行吃掉，导致「注释吞掉下一行代码」这类完全看不出原因的语法错误。
# 这个问题已经出现过多次，放在这里拦住比事后排查划算。
# 注意：Web 后端已迁入 pa2d/src/platform/web/，同样要求 BOM（em++ 能正常处理）。
# 只有 web/ 下的站点与构建脚本不在此范围。
file(GLOB_RECURSE PA2D_ENCODING_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/pa2d/include/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/pa2d/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/pa2d/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/pa2d/src/platform/*/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/pa2d/src/platform/*/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/dev/tests/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/examples/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/extensions/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/extensions/*.cpp")

set(PA2D_BAD_ENCODING "")
foreach(_f IN LISTS PA2D_ENCODING_FILES)
    file(READ "${_f}" _head LIMIT 3 HEX)
    if(NOT _head STREQUAL "efbbbf")
        list(APPEND PA2D_BAD_ENCODING "${_f}")
    endif()
endforeach()
if(PA2D_BAD_ENCODING)
    string(REPLACE ";" "\n  " _list "${PA2D_BAD_ENCODING}")
    message(FATAL_ERROR
        "以下源文件缺少 UTF-8 BOM，MSVC 会按 GBK 解析并产生难以定位的语法错误：\n"
        "  ${_list}\n"
        "修复（PowerShell）：\n"
        "  \$p='<文件>'; \$t=[IO.File]::ReadAllText(\$p,[Text.Encoding]::UTF8); "
        "[IO.File]::WriteAllText(\$p,\$t,[Text.UTF8Encoding]::new(\$true))")
endif()

# 包含子项目：

# 只想要库的人可以关掉其余部分，构建时间和产物都会少很多：
#     cmake -S . -B build -DPA2D_BUILD_EXAMPLES=OFF -DPA2D_BUILD_TESTS=OFF
if(PA2D_IS_TOP_LEVEL)
    set(_pa2d_opt_default ON)     # 独立构建：示例与测试都编
else()
    set(_pa2d_opt_default OFF)    # 作为子项目：只要库
endif()
option(PA2D_BUILD_EXAMPLES   "构建 examples/ 里的示例程序"        ${_pa2d_opt_default})
option(PA2D_BUILD_TESTS      "构建 dev/tests 里的测试与诊断台"     ${_pa2d_opt_default})
option(PA2D_BUILD_TOOLS      "构建 dev/tools 里的开发工具"         ${_pa2d_opt_default})
option(PA2D_BUILD_EXTENSIONS "构建 extensions/ 里的扩展"           ${_pa2d_opt_default})

# 库本体始终构建
add_subdirectory ("pa2d")

if(PA2D_BUILD_TESTS)
    add_subdirectory ("dev/tests")
endif()
if(PA2D_BUILD_TOOLS)
    add_subdirectory ("dev/tools")
endif()
if(PA2D_BUILD_EXTENSIONS)
    add_subdirectory ("extensions")
endif()
if(PA2D_BUILD_EXAMPLES)
    add_subdirectory ("examples")
endif()
