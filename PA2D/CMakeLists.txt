project(pa2d)
# 自动查找源文件
file(GLOB SOURCES
    "src/*.cpp"
    "src/geometry/*.cpp"
    "src/draw/*.cpp"
    "src/internal/*.cpp"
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
# [dsh] Non-MSVC compilers need -mavx2 to enable _mm256_* intrinsics
if(NOT MSVC)
    target_compile_options(pa2d PRIVATE -mavx2 -mfma)
endif()


# [dsh] Non-MSVC toolchains need explicit system libraries
# (MSVC handles these via #pragma comment(lib) in pa2d.h)
if(NOT MSVC AND WIN32)
    target_link_libraries(pa2d PUBLIC gdiplus ole32 windowscodecs shell32 user32 gdi32 winmm)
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