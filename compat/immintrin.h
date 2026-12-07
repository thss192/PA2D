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
//
// 注意 PA2D_INSIDE_SIMDE 哨兵：SIMDe 的 simde-features.h 会去 include
// <emmintrin.h> 之类的系统头来探测原生支持。如果那时又命中我们这套垫片，
// 就会回到 SIMDe 内部、在宏还没定义好的状态下展开，报出
// "unknown type name 'SIMDE_BEGIN_DECLS_'" 之类的错。哨兵让这些探测拿到
// 一个空壳头，SIMDe 也就正确地认为「没有原生 SSE」，转用软件实现。
#pragma once

#if defined(PA2D_USE_SIMDE) || defined(__EMSCRIPTEN__)

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#define PA2D_INSIDE_SIMDE 1
#include <simde/x86/sse.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse3.h>
#include <simde/x86/ssse3.h>
#include <simde/x86/sse4.1.h>
#include <simde/x86/sse4.2.h>
#include <simde/x86/avx.h>
#include <simde/x86/avx2.h>
#include <simde/x86/fma.h>
#undef PA2D_INSIDE_SIMDE

#else

#include_next <immintrin.h>

#endif