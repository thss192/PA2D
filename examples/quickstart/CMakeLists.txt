# 最小可用工程：把本目录的两个文件拷到你的工程里，改 main.cpp 就能开始写
cmake_minimum_required(VERSION 3.20)
project(hello LANGUAGES CXX)

# 指向 PA2D 仓库的位置。按上手文档做的用户，仓库在 third_party/PA2D
add_subdirectory(third_party/PA2D)

add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE pa2d)