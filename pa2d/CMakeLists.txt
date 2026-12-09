project(pa2d)

# ---------- 平台后端选择 ----------
# 每个平台在 src/platform/<名字>/ 下提供同名实现文件：
#     loop.cpp  draw_text.cpp  image_loader.cpp  version.cpp
# Windows 另有 window.cpp（窗口/菜单/光标等桌面专属能力，其它平台不实现）。
# 文件名在各平台保持一致，是为了让「同一个头文件配一个不同的实现」这条规则
# 一眼可见：看目录就知道哪个头由谁实现。
if(EMSCRIPTEN)
    set(PA2D_PLATFORM web)        # WebAssembly：页面画布 + Canvas2D 文字
elseif(WIN32)
    set(PA2D_PLATFORM win32)
elseif(APPLE)
    set(PA2D_PLATFORM posix)      # 文字/图片/版本复用 posix
    set(PA2D_COCOA_LOOP TRUE)     # 但主循环用 Cocoa 真窗口
else()
    set(PA2D_PLATFORM posix)      # Linux 等其他类 Unix：无窗口
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/${PA2D_PLATFORM}")
    message(FATAL_ERROR
        "尚未实现 ${PA2D_PLATFORM} 平台后端。\n"
        "已实现：win32（Windows）、posix（Linux）、cocoa（macOS 的 Loop）。新增平台需要创建 src/platform/${PA2D_PLATFORM}/ 并放入：\n"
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
# macOS：把 posix 的无窗口 Loop 换成 Cocoa 真窗口版本
if(PA2D_COCOA_LOOP)
    list(REMOVE_ITEM SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/posix/loop.cpp")
    list(APPEND SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/cocoa/loop.mm")
    enable_language(OBJCXX)
endif()

# 创建静态库
add_library(pa2d STATIC ${SOURCES} )

if(PA2D_COCOA_LOOP)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/platform/cocoa/loop.mm"
        PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_link_libraries(pa2d PUBLIC "-framework Cocoa")
endif()
# 设置包含目录
target_include_directories(pa2d
    PUBLIC 
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>   # [dsh] 安装后可见的 include 目录
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
# 设置输出目录
# 独立构建时集中到 build/lib；被当子项目时用默认位置，
# 免得把 pa2d.lib 塞进用户自己的 build/lib 里和其它库混在一起。
if(PA2D_IS_TOP_LEVEL)
    set_target_properties(pa2d PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
        DEBUG_POSTFIX "d"
    )
else()
    set_target_properties(pa2d PROPERTIES DEBUG_POSTFIX "d")
endif()
# [dsh] SIMD 实现选择（x86 原生 AVX2 / 其它架构走 SIMDe）
include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/pa2d_simd.cmake")
pa2d_apply_simd_flags(pa2d)

# [dsh] Web 后端的额外设置：
#   - 平台层用到 win32 风格的整型别名，强制包含
#   - 文本编码约定为 UTF-8（桌面端默认跟随系统 ANSI）
#   - 平台层自己的头文件目录（web_abi.h / frame_convert.h / win32_types.h）
if(EMSCRIPTEN)
    target_compile_options(pa2d PRIVATE -include cstddef -include win32_types.h)
    target_include_directories(pa2d PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/web)
    target_compile_definitions(pa2d PRIVATE PA2D_TEXT_ENCODING_DEFAULT_UTF8=1)
endif()


# [dsh] Non-MSVC toolchains need explicit system libraries
# (MSVC handles these via #pragma comment(lib) in pa2d.h)
if(NOT MSVC AND WIN32)
    target_link_libraries(pa2d PUBLIC gdiplus ole32 windowscodecs shell32 user32 gdi32 winmm)
endif()

# [dsh] POSIX 后端依赖（Linux 与 macOS 共用同一套 posix 实现）：
# FreeType 负责文字，fontconfig 做字体族匹配，libpng 负责图片。
# macOS 上这些通过 Homebrew 安装，需要 pkg-config 能找到它们
#（CI 里设置 PKG_CONFIG_PATH 指向 brew 的 opt 目录）。
# 注意条件里不能排除 APPLE —— 排除会导致 macOS 上既不找依赖也不加
# include 目录，编译时直接报 ft2build.h / png.h 找不到。
if(NOT WIN32)
    find_package(PkgConfig REQUIRED)
    # 用 IMPORTED_TARGET：pkg-config 的 <PREFIX>_LIBRARIES 只是库名（-lfreetype），
    # 而 Homebrew 的 freetype/fontconfig 是 keg-only，不在默认搜索路径里，
    # 直接链库名会得到 ld: library not found 之类的错误。
    # IMPORTED_TARGET 会把完整路径与 include 目录一起带上。
    pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
    pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
    find_package(PNG REQUIRED)
    target_link_libraries(pa2d PUBLIC
        PkgConfig::FREETYPE
        PkgConfig::FONTCONFIG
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
