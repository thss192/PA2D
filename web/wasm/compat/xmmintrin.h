// WebAssembly compatibility shim for <xmmintrin.h> (SSE).
#pragma once

#ifdef __EMSCRIPTEN__

#ifndef SIMDE_ENABLE_NATIVE_ALIASES
#define SIMDE_ENABLE_NATIVE_ALIASES
#endif

#include <simde/x86/sse.h>

#else

#include_next <xmmintrin.h>

#endif