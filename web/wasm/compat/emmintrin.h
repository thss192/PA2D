// WebAssembly compatibility shim for <emmintrin.h> (SSE2).
// Mirrors compat/immintrin.h: route through SIMDe on wasm, pass through natively.
#pragma once

#ifdef __EMSCRIPTEN__

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#include <simde/x86/sse.h>
#include <simde/x86/sse2.h>

#else

#include_next <emmintrin.h>

#endif