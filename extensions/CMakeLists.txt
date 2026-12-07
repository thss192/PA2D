project(extensions)

# 扩展本体（图形/滤镜）是跨平台的，做成静态库，各平台都会编译验证。
file(GLOB EXTENSION_SOURCES CONFIGURE_DEPENDS
    "graphics/src/*.cpp"
    "filter/src/*.cpp"
)

add_library(extensions_lib STATIC ${EXTENSION_SOURCES})
target_link_libraries(extensions_lib PUBLIC pa2d)
target_include_directories(extensions_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/filter/include
    ${CMAKE_CURRENT_SOURCE_DIR}/compiler/include
)
# Non-MSVC compilers need -mavx2 to enable _mm256_* intrinsics
if(NOT MSVC)
    target_compile_options(extensions_lib PRIVATE -mavx2 -mfma)
endif()

# 演示程序 extensions.cpp 用了 Window（开窗口 + waitForClose），
# 属于桌面专属能力，非 Windows 平台没有实现，只在 Windows 构建。
if(WIN32)
    add_executable(extensions "extensions.cpp")
    target_link_libraries(extensions PRIVATE extensions_lib)
else()
    message(STATUS "跳过 extensions/extensions.cpp：它使用 Window，仅 Windows 可用")
endif()