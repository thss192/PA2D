project(pa2d)

# ---------- 平台后端选择 ----------
# 每个平台在 src/platform/<名字>/ 下提供同名实现文件：
#     loop.cpp  draw_text.cpp  image_loader.cpp  version.cpp
# Windows 另有 window.cpp（窗口/菜单/光标等桌面专属能力，其它平台不实现）。
# 文件名在各平台保持一致，是为了让「同一个头文件配一个不同的实现」这条规则
# 一眼可见：看目录就知道哪个头由谁实现。
if(WIN32)
    set(PA2D_PLATFORM win32)
elseif(APPLE)
    set(PA2D_PLATFORM posix)   # macOS 与 Linux 共用同一套无窗口后端
else()
    set(PA2D_PLATFORM posix)
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/${PA2D_PLATFORM}")
    message(FATAL_ERROR
        "尚未实现 ${PA2D_PLATFORM} 平台后端。\n"
        "已实现：win32（Windows）、posix（Linux 无窗口）。新增平台需要创建 src/platform/${PA2D_PLATFORM}/ 并放入：\n"
        "    loop.cpp  draw_text.cpp  image_loader.cpp  version.cpp\n"
        "（window.cpp 属于桌面专属能力，非 Windows 平台不做。）")
endif()

# 自动查找源文件
# 注意 src/platform/ 不会被 "src/*.cpp" 命中（GLOB 不递归），平台后端单独列出
file(GLOB SOURCES
    "src/*.cpp"
    "src/geometry/*.cpp"
    "src/draw/*.cpp"
    "src/internal/*.cpp"
    "src/platform/${PA2D_PLATFORM}/*.cpp"
)
# 创建静态库
add_library(pa2d STATIC ${SOURCES} )
# 设置包含目录
target_include_directories(pa2d
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>   # [dsh] 安装后可见的 include 目录
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
# 设置输出目录
set_target_properties(pa2d PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    DEBUG_POSTFIX "d"
)
# [dsh] SIMD 策略：
#   x86 + AVX2 → 原生 intrinsics（GCC/Clang 需要 -mavx2，MSVC 默认可用）
#   其它架构（ARM 等）→ 把 <immintrin.h> 路由到 SIMDe，用 NEON 模拟 256 位运算
set(PA2D_NATIVE_AVX2 FALSE)
if(MSVC)
    set(PA2D_NATIVE_AVX2 TRUE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64|i.86|i686")
    set(PA2D_NATIVE_AVX2 TRUE)
endif()

if(PA2D_NATIVE_AVX2)
    if(NOT MSVC)
        target_compile_options(pa2d PRIVATE -mavx2 -mfma)
    endif()
else()
    # 需要外部提供 SIMDe：-DPA2D_SIMDE_DIR=<simde 仓库根目录>
    if(NOT PA2D_SIMDE_DIR)
        message(FATAL_ERROR
            "当前架构（${CMAKE_SYSTEM_PROCESSOR}）没有原生 AVX2，需要 SIMDe 模拟。\n"
            "请配置：-DPA2D_SIMDE_DIR=<simde 仓库根目录>\n"
            "获取：git clone --depth 1 https://github.com/simd-everywhere/simde.git")
    endif()
    if(NOT EXISTS "${PA2D_SIMDE_DIR}/simde/x86/avx2.h")
        message(FATAL_ERROR "PA2D_SIMDE_DIR 下找不到 simde/x86/avx2.h：${PA2D_SIMDE_DIR}")
    endif()
    message(STATUS "PA2D: ${CMAKE_SYSTEM_PROCESSOR} 无原生 AVX2，改用 SIMDe（${PA2D_SIMDE_DIR}）")
    target_include_directories(pa2d PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../compat
        ${PA2D_SIMDE_DIR})
    target_compile_definitions(pa2d PRIVATE PA2D_USE_SIMDE=1)
endif()


# [dsh] Non-MSVC toolchains need explicit system libraries
# (MSVC handles these via #pragma comment(lib) in pa2d.h)
if(NOT MSVC AND WIN32)
    target_link_libraries(pa2d PUBLIC gdiplus ole32 windowscodecs shell32 user32 gdi32 winmm)
endif()

# [dsh] POSIX（Linux）后端依赖：FreeType 负责文字，fontconfig 做字体族匹配，
# libpng 负责图片。都是各发行版的常见包。
if(NOT WIN32 AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(FREETYPE REQUIRED freetype2)
    pkg_check_modules(FONTCONFIG REQUIRED fontconfig)
    find_package(PNG REQUIRED)
    target_include_directories(pa2d PRIVATE
        ${FREETYPE_INCLUDE_DIRS}
        ${FONTCONFIG_INCLUDE_DIRS})
    target_link_libraries(pa2d PUBLIC
        ${FREETYPE_LIBRARIES}
        ${FONTCONFIG_LIBRARIES}
        PNG::PNG)
endif()

# ---------- [dsh] install / package export: usable via find_package(pa2d) ----------
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS pa2d EXPORT pa2dTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/include/pa2d.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(EXPORT pa2dTargets
    FILE pa2dTargets.cmake
    NAMESPACE pa2d::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pa2d
)

# ---------- [dsh] pkg-config 文件（Linux / macOS 上的非 CMake 项目用）----------
if(NOT WIN32)
    set(PA2D_PC_PRIVATE_LIBS "-lfreetype -lfontconfig -lpng")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/pa2d.pc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/pa2d.pc" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/pa2d.pc"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/pa2dConfigVersion.cmake"
    VERSION ${PASDK_VERSION}
    COMPATIBILITY SameMajorVersion
)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/pa2dConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/pa2dConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pa2d
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/pa2dConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/pa2dConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/pa2d
)
