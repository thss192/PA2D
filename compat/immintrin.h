// [dsh] <immintrin.h> 兼容垫片。
//
// 库的光栅核心是照 AVX2 intrinsics 写的。以下两种场合目标平台没有原生 AVX2：
//   - WebAssembly（Emscripten 不为 wasm32 提供 AVX/AVX2）
//   - ARM（macOS Apple Silicon、树莓派等）
// 这时把每一个 intrinsic 路由到 SIMDe，由它用 128 位 NEON / wasm SIMD
// 甚至纯标量代码模拟 256 位运算。
//
// 用法：构建系统把本目录放到 include 路径的前面，并定义 PA2D_USE_SIMDE，
// 于是源码里的 `#include <immintrin.h>` 会先命中这里。
#pragma once

#if defined(PA2D_USE_SIMDE) || defined(__EMSCRIPTEN__)

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#include <simde/x86/sse.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse3.h>
#include <simde/x86/ssse3.h>
#include <simde/x86/sse4.1.h>
#include <simde/x86/sse4.2.h>
#include <simde/x86/avx.h>
#include <simde/x86/avx2.h>
#include <simde/x86/fma.h>

#else

#include_next <immintrin.h>

#endif