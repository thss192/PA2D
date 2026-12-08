project(tools)

# 渲染性能基准：测各图元的 ms/次 与 Mpx/s，用来判断优化是否有效。
# 不参与 CI 的构建失败判据，只是手动跑的测量工具。
add_executable(bench_render "bench_render.cpp")
target_link_libraries(bench_render PRIVATE pa2d)