// [dsh] <emmintrin.h> 兼容垫片，见 immintrin.h 的说明。
//
// PA2D_INSIDE_SIMDE 有定义时说明是 SIMDe 自己在探测系统头，这里只给空壳，
// 否则会形成包含递归。
#pragma once

#if defined(PA2D_USE_SIMDE) || defined(__EMSCRIPTEN__)

#if defined(PA2D_INSIDE_SIMDE)

// SIMDe 内部探测：什么都不提供，让 SIMDe 认为没有原生 SSE2

#else

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#define PA2D_INSIDE_SIMDE 1
#include <simde/x86/sse.h>
#include <simde/x86/sse2.h>
#undef PA2D_INSIDE_SIMDE

#endif

#else

#include_next <emmintrin.h>

#endif