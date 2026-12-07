cmake_minimum_required(VERSION 3.20)
project(PA2DDemo LANGUAGES CXX)

# 使用随包的 SDK（与 template/ 同级的 sdk/）
set(PA2D_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../sdk")

add_executable(PA2DDemo main.cpp)
target_include_directories(PA2DDemo PRIVATE "${PA2D_ROOT}/include")

if(MSVC)
    target_link_directories(PA2DDemo PRIVATE "${PA2D_ROOT}/lib/x64")
    # pa2d.h 里已用 #pragma comment(lib) 指定 pa2d.lib / pa2dd.lib
else()
    target_link_directories(PA2DDemo PRIVATE "${PA2D_ROOT}/lib/x64")
    target_link_libraries(PA2DDemo PRIVATE pa2d gdiplus ole32 windowscodecs shell32 user32 gdi32 winmm)
endif()