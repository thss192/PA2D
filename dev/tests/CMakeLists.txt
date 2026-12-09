project(tests)

# 渲染冒烟测试：纯 Canvas，不依赖窗口，所有平台都能构建和运行
add_executable(render_smoke "render_smoke.cpp")
target_link_libraries(render_smoke PRIVATE pa2d)

# 主循环冒烟测试：验证 Loop 能推进、能退出。
# Windows / macOS 会真的开一个窗口，Linux 是无窗口模式。
add_executable(loop_smoke "loop_smoke.cpp")
target_link_libraries(loop_smoke PRIVATE pa2d)

# 渲染缺陷观察台：用眼睛对比几个已知问题，需要开窗口（Windows / macOS）。
# 也支持 PA2D_SNAPSHOT=out.ppm 无窗口出图，方便存档。
add_executable(tests "tests.cpp")
target_link_libraries(tests PRIVATE pa2d)

# sector 诊断台：把各种角度输入逐一画出来并统计像素数
add_executable(sector_probe "sector_probe.cpp")
target_link_libraries(sector_probe PRIVATE pa2d)

# triangle 诊断台：统计灰度级数，判断填充有没有抗锯齿
add_executable(triangle_probe "triangle_probe.cpp")
target_link_libraries(triangle_probe PRIVATE pa2d)

# polyline 诊断台：对比 line 与 polyline 的粗细、转角、端点
add_executable(polyline_probe "polyline_probe.cpp")
target_link_libraries(polyline_probe PRIVATE pa2d)

# ellipse 诊断台：对比 4 参数与 5 参数重载的实际尺寸
add_executable(ellipse_probe "ellipse_probe.cpp")
target_link_libraries(ellipse_probe PRIVATE pa2d)

# 混合与采样诊断台：A1/A2/A3/A5/A7 的期望值与实测值对照
add_executable(blend_probe "blend_probe.cpp")
target_link_libraries(blend_probe PRIVATE pa2d)

# 功能展示板：每个绘图函数各画一格，兼作可视化回归
add_executable(showcase "showcase.cpp")
target_link_libraries(showcase PRIVATE pa2d)

# 像素内存序自检：同一份代码在 BGRA / RGBA 两种模式下都必须给出相同的颜色语义。
# 默认构建只覆盖 BGRA；RGBA 模式可手动配置 -DPA2D_PIXEL_RGBA=1 再跑一次。
add_executable(color_order "color_order.cpp")
target_link_libraries(color_order PRIVATE pa2d)