#pragma once
#include <cstdint>
namespace pa2d {
    // !!! 这里的 Color 必须与 pa2d.h 里的那份保持一致 !!!
    // pa2d.h 对外安装、必须自包含，所以结构体在两处各写了一份。
    // 库内部只用这个头，用户只用 pa2d.h —— 两边定义一旦不同就是 ODR 违规，
    // 表现为「用户设的颜色和渲染出来的不一致」。
    //
    // 像素内存字节序：
    //   默认 BGRA（对齐 Win32 DIB）
    //   Web  RGBA（浏览器的 ImageData 就是 RGBA，省掉上屏前的通道交换）
#if defined(__EMSCRIPTEN__) && !defined(PA2D_PIXEL_BGRA)
#define PA2D_PIXEL_RGBA 1
#endif
    struct Color {
        union {
            uint32_t data, argb;
#ifdef PA2D_PIXEL_RGBA
            struct { uint8_t r, g, b, a; };
#else
            struct { uint8_t b, g, r, a; };
#endif
            struct { uint32_t rgb : 24, _ : 8; };
        };
        Color() :data(0) {}
#ifdef PA2D_PIXEL_RGBA
        // 数值格式始终是 0xAARRGGBB；RGBA 内存序需要字节 R,G,B,A，故存入前对调 R/B
        Color(uint32_t argb) : data(
            (argb & 0xFF00FF00u) | ((argb & 0x00FF0000u) >> 16) | ((argb & 0x000000FFu) << 16)) {}
#else
        Color(uint32_t argb) :data(argb) {}
#endif
        Color(uint8_t a, uint8_t r, uint8_t g, uint8_t b) :a(a), r(r), g(g), b(b) {}
        Color(uint8_t r, uint8_t g, uint8_t b) : a(255), r(r), g(g), b(b) {}
        Color(uint8_t alpha, const Color& base) : data(((uint32_t)alpha << 24) | (base.data & 0x00FFFFFF)) {}
        operator uint32_t() const { return data; }
    };
    extern const Color White, Black,     None,
                       Red,   Green,     Blue,
                       Cyan,  Magenta,   Yellow,
                       Gray,  LightGray, DarkGray;
}