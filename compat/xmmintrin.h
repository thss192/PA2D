// [dsh] <xmmintrin.h>（SSE）兼容垫片，见 immintrin.h 的说明。
#pragma once

#if defined(PA2D_USE_SIMDE) || defined(__EMSCRIPTEN__)

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#include <simde/x86/sse.h>

#else

#include_next <xmmintrin.h>

#endif