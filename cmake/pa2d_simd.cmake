# [dsh] 给某个目标选择 SIMD 实现。
#
#   x86_64（Windows / Linux / Intel Mac）→ 原生 AVX2 intrinsics
#   其它架构（Apple Silicon 等）         → compat/ 垫片 + SIMDe，用 NEON 模拟
#
# pa2d 与 extensions 都用 AVX2 intrinsics，两边必须走同一套策略，
# 否则在 ARM 上会出现「库能编译、扩展不能」这种半死不活的状态。
function(pa2d_apply_simd_flags target)
    # WebAssembly：没有原生 AVX2，但可以用 wasm SIMD128。
    # SIMDe 会把 AVX2 intrinsics 映射过去（下面的通用 SIMDe 分支负责 include 它），
    # 这里只需要打开 wasm 的 SIMD 支持。
    if(EMSCRIPTEN)
        target_compile_options(${target} PRIVATE -msimd128)
    endif()

    set(_native FALSE)
    if(MSVC)
        set(_native TRUE)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64|i.86|i686")
        set(_native TRUE)
    endif()

    if(_native)
        if(NOT MSVC)
            target_compile_options(${target} PRIVATE -mavx2 -mfma)
        endif()
        return()
    endif()

    # 非 x86：需要 SIMDe
    if(NOT PA2D_SIMDE_DIR)
        message(FATAL_ERROR
            "当前架构（${CMAKE_SYSTEM_PROCESSOR}）没有原生 AVX2，需要 SIMDe 模拟。\n"
            "请配置：-DPA2D_SIMDE_DIR=<simde 仓库根目录>\n"
            "获取：git clone --depth 1 https://github.com/simd-everywhere/simde.git")
    endif()
    if(NOT EXISTS "${PA2D_SIMDE_DIR}/simde/x86/avx2.h")
        message(FATAL_ERROR "PA2D_SIMDE_DIR 下找不到 simde/x86/avx2.h：${PA2D_SIMDE_DIR}")
    endif()

    get_filename_component(_compat "${CMAKE_CURRENT_LIST_DIR}/../compat" ABSOLUTE)
    message(STATUS "PA2D: ${target} 在 ${CMAKE_SYSTEM_PROCESSOR} 上无原生 AVX2，改用 SIMDe")

    target_include_directories(${target} PRIVATE ${_compat} ${PA2D_SIMDE_DIR})
    target_compile_definitions(${target} PRIVATE PA2D_USE_SIMDE=1)
endfunction()
