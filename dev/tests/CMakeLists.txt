project(tests)

# 渲染冒烟测试：纯 Canvas，不依赖窗口，所有平台都能构建和运行
add_executable(render_smoke "render_smoke.cpp")
target_link_libraries(render_smoke PRIVATE pa2d)

# 主循环冒烟测试：验证 Loop 能推进、能退出。
# Windows / macOS 会真的开一个窗口，Linux 是无窗口模式。
add_executable(loop_smoke "loop_smoke.cpp")
target_link_libraries(loop_smoke PRIVATE pa2d)

# 下面这个是手写的 Window 演示（开窗口 + waitForClose），属桌面专属能力，
# 非 Windows 平台没有 Window 实现，因此只在 Windows 上构建。
if(WIN32)
    add_executable (tests "tests.cpp" )
    target_link_libraries(tests PRIVATE pa2d)
else()
    message(STATUS "跳过 dev/tests/tests.cpp：它使用 Window，仅 Windows 可用")
endif()