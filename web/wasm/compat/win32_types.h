// Minimal Win32 type aliases so pa2d/include/window.h parses on non-Windows
// targets (it declares a few Win32-typed members outside the _WIN32 guard).
#pragma once

#if !defined(_WIN32)

#include <cstdint>

typedef intptr_t LRESULT;
typedef unsigned int UINT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef void* HWND;
typedef void* HMENU;
typedef void* HICON;
typedef void* HCURSOR;
#ifndef CALLBACK
#define CALLBACK
#endif

#endif