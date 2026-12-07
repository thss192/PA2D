cmake_minimum_required(VERSION 3.20)
project(PA2DDemo LANGUAGES CXX)

# 使用随包的 SDK（与 template/ 同级的 sdk/）
set(PA2D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../sdk")

# 按目标架构选库目录：x64 -> lib/x64，x86 -> lib/x86
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(PA2D_ARCH "x64")
else()
    set(PA2D_ARCH "x86")
endif()
set(PA2D_LIBDIR "${PA2D_ROOT}/lib/${PA2D_ARCH}")

message(STATUS "PA2D arch: ${PA2D_ARCH}  ->  ${PA2D_LIBDIR}")

add_executable(PA2DDemo main.cpp)
target_include_directories(PA2DDemo PRIVATE "${PA2D_ROOT}/include")
target_link_directories(PA2DDemo PRIVATE "${PA2D_LIBDIR}")

if(NOT MSVC)
    # MSVC 由 pa2d.h 里的 #pragma comment(lib) 自动链接；其它编译器要显式写
    target_link_libraries(PA2DDemo PRIVATE pa2d gdiplus ole32 windowscodecs shell32 user32 gdi32 winmm)
endif()