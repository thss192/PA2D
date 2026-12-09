// [dsh] 本文件由 DSH 生成：帧缓冲格式转换（PA2D 的 BGRA 内存序 -> ImageData 的 RGBA）。
//
// 为什么单独抽出来：这段转换此前内联在 window_web.cpp 的 presentBuffer 里，
// 逐像素做 4 次移位。实测 800x600 下它要 2.40 ms，比整个光栅（2.22 ms）还贵。
// 抽成独立头文件后，基准（wasm/test/bench_split.cpp）和真实渲染路径共用同一份实现，
// 优化效果可以直接量出来，而不是"改完再猜"。
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#if defined(__wasm_simd128__)
#include <wasm_simd128.h>
#endif

namespace pa2d {
namespace web {

// 一个像素在内存里是 { b, g, r, a }，而 ImageData 要求 { r, g, b, a }。
// 所以只需在每个 4 字节组内交换第 0 和第 2 个字节。
inline void bgraToRgba(const uint32_t* src, uint8_t* dst, std::size_t pixelCount) {
#ifdef PA2D_PIXEL_RGBA
    // 画布内存序已经是 RGBA（见 pa2d.h），不需要交换通道
    std::memcpy(dst, src, pixelCount * 4);
    return;
#endif
    std::size_t i = 0;

#if defined(__wasm_simd128__)
    // 每条 shuffle 指令处理 4 个像素；循环展开 4 次以摊薄循环开销
    const v128_t mask_unused = wasm_i8x16_splat(0);  // 仅为保持与旧工具链的兼容写法
    (void)mask_unused;
    for (; i + 16 <= pixelCount; i += 16) {
        v128_t v0 = wasm_v128_load(src + i);
        v128_t v1 = wasm_v128_load(src + i + 4);
        v128_t v2 = wasm_v128_load(src + i + 8);
        v128_t v3 = wasm_v128_load(src + i + 12);
        v0 = wasm_i8x16_shuffle(v0, v0, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        v1 = wasm_i8x16_shuffle(v1, v1, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        v2 = wasm_i8x16_shuffle(v2, v2, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        v3 = wasm_i8x16_shuffle(v3, v3, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        wasm_v128_store(dst + (std::size_t)i * 4, v0);
        wasm_v128_store(dst + (std::size_t)i * 4 + 16, v1);
        wasm_v128_store(dst + (std::size_t)i * 4 + 32, v2);
        wasm_v128_store(dst + (std::size_t)i * 4 + 48, v3);
    }
    for (; i + 4 <= pixelCount; i += 4) {
        v128_t v = wasm_v128_load(src + i);
        v = wasm_i8x16_shuffle(v, v, 2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        wasm_v128_store(dst + (std::size_t)i * 4, v);
    }
#endif

    // 尾部与无 SIMD 环境：标量逐像素
    for (; i < pixelCount; ++i) {
        const uint32_t v = src[i];
        uint8_t* p = dst + (std::size_t)i * 4;
        p[0] = (uint8_t)(v >> 16);
        p[1] = (uint8_t)(v >> 8);
        p[2] = (uint8_t)(v);
        p[3] = (uint8_t)(v >> 24);
    }
}

} // namespace web
} // namespace pa2d