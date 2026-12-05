// WebAssembly compatibility shim for <immintrin.h>.
//
// PA2D's raster core is written against AVX2 intrinsics. Emscripten's clang
// does not provide AVX/AVX2 intrinsics for the wasm32 target, so we route
// every intrinsic through SIMDe, which emulates 256-bit AVX2 operations on
// top of 128-bit wasm SIMD (or plain scalar code when SIMD is unavailable).
//
// This header is placed on the include path *ahead* of the toolchain headers,
// so `#include <immintrin.h>` in the library sources resolves here.
#pragma once

#ifdef __EMSCRIPTEN__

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