// blend_utils.h
#include"../include/color.h"
#include <immintrin.h>
#include <emmintrin.h>


namespace pa2d {
    namespace utils {
        const float GEOMETRY_PI = 3.14159265358979323846f;
        const float GEOMETRY_EPSILON = 1e-6f;

        namespace simd {
            // AVX 常量
            extern const __m256 ZERO_256;
            extern const __m256 ONE_256;
            extern const __m256 _255_256;
            extern const __m256 _255_RECIP_256;

            // 几何相关常量
            extern const __m256 HALF_PIXEL_256;  // 0.5f
            extern const __m256 ANTIALIAS_RANGE_256;  // 1.0f
            extern const __m256 ANTIALIAS_RANGE_INV_256;  // 1.0f / 1.0f = 1.0f

            extern const __m256i MASK_RED;
            extern const __m256i MASK_GREEN;
            extern const __m256i MASK_BLUE;
            extern const __m256i MASK_ALPHA;
            extern const __m256i SHIFT_8;
            extern const __m256i SHIFT_16;
            extern const __m256i SHIFT_24;

            // SSE 常量
            extern const __m128 ZERO_128;
            extern const __m128 ONE_128;
            extern const __m128 _255_128;
            extern const __m128 _255_RECIP_128;

            // 几何相关常量
            extern const __m128 HALF_PIXEL_128;  // 0.5f
            extern const __m128 ANTIALIAS_RANGE_128;  // 1.0f
            extern const __m128 ANTIALIAS_RANGE_INV_128;  // 1.0f / 1.0f = 1.0f

            extern const __m128i MASK_RED_128;
            extern const __m128i MASK_GREEN_128;
            extern const __m128i MASK_BLUE_128;
            extern const __m128i SHIFT_8_128;
            extern const __m128i SHIFT_16_128;
            extern const __m128i SHIFT_24_128;
        }


        inline __m256i blend_pixels_avx(
            const __m256& combinedAlpha,
            const __m256i& dest,
            const __m256& srcR_01,
            const __m256& srcG_01,
            const __m256& srcB_01
        ) {
            using namespace simd; // 使用命名空间中的常量

            // 1. 解包目标
#ifdef PA2D_PIXEL_RGBA
            __m256i r_i = _mm256_and_si256(dest, MASK_BLUE);
            __m256i g_i = _mm256_and_si256(_mm256_srli_epi32(dest, 8), MASK_BLUE);
            __m256i b_i = _mm256_and_si256(_mm256_srli_epi32(dest, 16), MASK_BLUE);
#else
            __m256i b_i = _mm256_and_si256(dest, MASK_BLUE);
            __m256i g_i = _mm256_and_si256(_mm256_srli_epi32(dest, 8), MASK_BLUE);
            __m256i r_i = _mm256_and_si256(_mm256_srli_epi32(dest, 16), MASK_BLUE);
#endif
            __m256i a_i = _mm256_srli_epi32(dest, 24);

            __m256 fb = _mm256_mul_ps(_mm256_cvtepi32_ps(b_i), _255_RECIP_256);
            __m256 fg = _mm256_mul_ps(_mm256_cvtepi32_ps(g_i), _255_RECIP_256);
            __m256 fr = _mm256_mul_ps(_mm256_cvtepi32_ps(r_i), _255_RECIP_256);
            __m256 fa = _mm256_mul_ps(_mm256_cvtepi32_ps(a_i), _255_RECIP_256); // DstA

            // 2. 混合
            __m256 invCombinedAlpha = _mm256_sub_ps(ONE_256, combinedAlpha); // 1 - SrcA

            // OutA = SrcA + DstA * (1 - SrcA)
            __m256 blendedA = _mm256_add_ps(combinedAlpha, _mm256_mul_ps(fa, invCombinedAlpha));

            __m256 invOutAlpha = _mm256_div_ps(ONE_256, blendedA);
            __m256 zero_mask = _mm256_cmp_ps(blendedA, ZERO_256, _CMP_EQ_OQ);
            invOutAlpha = _mm256_andnot_ps(zero_mask, invOutAlpha); // 避免除以 0

            // OutRGB = (SrcRGB * SrcA + DstRGB * DstA * (1 - SrcA)) / OutA
            __m256 numR = _mm256_add_ps(_mm256_mul_ps(srcR_01, combinedAlpha), _mm256_mul_ps(fr, _mm256_mul_ps(fa, invCombinedAlpha)));
            __m256 numG = _mm256_add_ps(_mm256_mul_ps(srcG_01, combinedAlpha), _mm256_mul_ps(fg, _mm256_mul_ps(fa, invCombinedAlpha)));
            __m256 numB = _mm256_add_ps(_mm256_mul_ps(srcB_01, combinedAlpha), _mm256_mul_ps(fb, _mm256_mul_ps(fa, invCombinedAlpha)));

            __m256 blendedR = _mm256_mul_ps(numR, invOutAlpha);
            __m256 blendedG = _mm256_mul_ps(numG, invOutAlpha);
            __m256 blendedB = _mm256_mul_ps(numB, invOutAlpha);

            // 3. 转换回 0-255
            __m256i ri = _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(blendedR, ZERO_256), ONE_256), _255_256));
            __m256i gi = _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(blendedG, ZERO_256), ONE_256), _255_256));
            __m256i bi = _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(blendedB, ZERO_256), ONE_256), _255_256));
            __m256i ai = _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_min_ps(_mm256_max_ps(blendedA, ZERO_256), ONE_256), _255_256));

            // 4. 打包
#ifdef PA2D_PIXEL_RGBA
            return _mm256_or_si256(
                _mm256_or_si256(_mm256_slli_epi32(ai, 24), _mm256_slli_epi32(bi, 16)),
                _mm256_or_si256(_mm256_slli_epi32(gi, 8), ri)
            );
#else
            return _mm256_or_si256(
                _mm256_or_si256(_mm256_slli_epi32(ai, 24), _mm256_slli_epi32(ri, 16)),
                _mm256_or_si256(_mm256_slli_epi32(gi, 8), bi)
            );
#endif
        }

        inline __m128i blend_pixels_sse(
            const __m128& combinedAlpha,
            const __m128i& dest,
            const __m128& srcR_01,
            const __m128& srcG_01,
            const __m128& srcB_01
        ) {
            using namespace simd; // 使用命名空间中的常量

            // 1. 解包
#ifdef PA2D_PIXEL_RGBA
            __m128i r_i = _mm_and_si128(dest, MASK_BLUE_128);
            __m128i g_i = _mm_and_si128(_mm_srli_epi32(dest, 8), MASK_BLUE_128);
            __m128i b_i = _mm_and_si128(_mm_srli_epi32(dest, 16), MASK_BLUE_128);
#else
            __m128i b_i = _mm_and_si128(dest, MASK_BLUE_128);
            __m128i g_i = _mm_and_si128(_mm_srli_epi32(dest, 8), MASK_BLUE_128);
            __m128i r_i = _mm_and_si128(_mm_srli_epi32(dest, 16), MASK_BLUE_128);
#endif
            __m128i a_i = _mm_srli_epi32(dest, 24);

            __m128 fb = _mm_mul_ps(_mm_cvtepi32_ps(b_i), _255_RECIP_128);
            __m128 fg = _mm_mul_ps(_mm_cvtepi32_ps(g_i), _255_RECIP_128);
            __m128 fr = _mm_mul_ps(_mm_cvtepi32_ps(r_i), _255_RECIP_128);
            __m128 fa = _mm_mul_ps(_mm_cvtepi32_ps(a_i), _255_RECIP_128);

            // 2. 混合
            __m128 invCombinedAlpha = _mm_sub_ps(ONE_128, combinedAlpha);
            __m128 blendedA = _mm_add_ps(combinedAlpha, _mm_mul_ps(fa, invCombinedAlpha));
            __m128 invOutAlpha = _mm_div_ps(ONE_128, blendedA);
            invOutAlpha = _mm_andnot_ps(_mm_cmpeq_ps(blendedA, ZERO_128), invOutAlpha);

            __m128 numR = _mm_add_ps(_mm_mul_ps(srcR_01, combinedAlpha), _mm_mul_ps(fr, _mm_mul_ps(fa, invCombinedAlpha)));
            __m128 numG = _mm_add_ps(_mm_mul_ps(srcG_01, combinedAlpha), _mm_mul_ps(fg, _mm_mul_ps(fa, invCombinedAlpha)));
            __m128 numB = _mm_add_ps(_mm_mul_ps(srcB_01, combinedAlpha), _mm_mul_ps(fb, _mm_mul_ps(fa, invCombinedAlpha)));

            __m128 blendedR = _mm_mul_ps(numR, invOutAlpha);
            __m128 blendedG = _mm_mul_ps(numG, invOutAlpha);
            __m128 blendedB = _mm_mul_ps(numB, invOutAlpha);

            // 3. 转换
            __m128i ri = _mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(blendedR, ZERO_128), ONE_128), _255_128));
            __m128i gi = _mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(blendedG, ZERO_128), ONE_128), _255_128));
            __m128i bi = _mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(blendedB, ZERO_128), ONE_128), _255_128));
            __m128i ai = _mm_cvtps_epi32(_mm_mul_ps(_mm_min_ps(_mm_max_ps(blendedA, ZERO_128), ONE_128), _255_128));

            // 4. 打包
#ifdef PA2D_PIXEL_RGBA
            return _mm_or_si128(
                _mm_or_si128(_mm_slli_epi32(ai, 24), _mm_slli_epi32(bi, 16)),
                _mm_or_si128(_mm_slli_epi32(gi, 8), ri)
            );
#else
            return _mm_or_si128(
                _mm_or_si128(_mm_slli_epi32(ai, 24), _mm_slli_epi32(ri, 16)),
                _mm_or_si128(_mm_slli_epi32(gi, 8), bi)
            );
#endif
        }

        // ============================================================================
        // [dsh] 8 位乘法归一化
        //
        // 用移位（>>8，即除以 256）会让每次混合少 1/255：opacity=255 只能到 254，
        // 多层叠加会持续变暗。下面的写法精确计算 a*b/255，且除法被编译器优化成乘加移位，
        // 与 >>8 开销相同（已用 MSVC /O2 的汇编确认）。
        // ============================================================================
        // ============================================================================
        // [dsh] 双线性采样的坐标上限
        //
        // 留 1 像素给右/下邻居，且必须 >= 0：宽度为 1 时 width-1.05 是负数，
        // floor 之后变成 -1，gather 会读到缓冲区之前的内存（表现为整张图变垃圾）。
        // ============================================================================
        inline float sampleLimit(int extent) {
            const float v = static_cast<float>(extent) - 1.05f;
            return v > 0.0f ? v : 0.0f;
        }

        inline uint32_t mul255(uint32_t a, uint32_t b) {
            return (a * b + 127u) / 255u;
        }

        // ============================================================================
        // [dsh] 预乘 alpha 的双线性插值
        //
        // 直通插值（RGB 与 A 各自独立加权）会让透明像素的 RGB 参与平均：
        // 一个 alpha=0、RGB=(0,0,0) 的透明像素会把边缘的红拉成暗红。
        // 正确做法是先把 RGB 乘上 alpha 再插值，最后除以合成后的 alpha。
        // ============================================================================
        inline Color bilinearPremul(const Color& c00, const Color& c10,
                                    const Color& c01, const Color& c11,
                                    float w1, float w2, float w3, float w4) {
            const float a = c00.a * w1 + c10.a * w2 + c01.a * w3 + c11.a * w4;
            if (a <= 0.0f) return Color(0, 0, 0, 0);

            const float inv = 255.0f / a;
            auto ch = [](float v) -> uint8_t {
                return static_cast<uint8_t>(v <= 0.0f ? 0.0f : (v >= 255.0f ? 255.0f : v));
            };
            auto mix = [&](uint8_t s0, uint8_t s1, uint8_t s2, uint8_t s3) -> float {
                const float pre = (s0 * static_cast<float>(c00.a) * w1 +
                                   s1 * static_cast<float>(c10.a) * w2 +
                                   s2 * static_cast<float>(c01.a) * w3 +
                                   s3 * static_cast<float>(c11.a) * w4) / 255.0f;
                return pre * inv;
            };
            return Color(ch(a), mix(c00.r, c10.r, c01.r, c11.r),
                         mix(c00.g, c10.g, c01.g, c11.g),
                         mix(c00.b, c10.b, c01.b, c11.b));
        }

        namespace simd {
            // a*b/255 的整数近似（四舍五入），对 0..255 的输入精确
            inline __m256i mul255_avx2(__m256i a, __m256i b) {
                __m256i t = _mm256_add_epi32(_mm256_mullo_epi32(a, b), _mm256_set1_epi32(128));
                t = _mm256_add_epi32(t, _mm256_srli_epi32(t, 8));
                return _mm256_srli_epi32(t, 8);
            }
            inline __m128i mul255_sse(__m128i a, __m128i b) {
                __m128i t = _mm_add_epi32(_mm_mullo_epi32(a, b), _mm_set1_epi32(128));
                t = _mm_add_epi32(t, _mm_srli_epi32(t, 8));
                return _mm_srli_epi32(t, 8);
            }

            // ========================================================================
            // [dsh] 预乘 alpha 的双线性插值（SIMD 版）
            //
            // 四点加权、先把 RGB 乘上 alpha、最后除以合成后的 alpha。
            // 原先这段计算在 buffer.cpp 里被复制了 18 遍（9 处采样 x AVX/SSE），
            // 任何一处改动都容易漏改，这里收成一个实现。
            // ========================================================================
            struct Texel8 {   // 8 个像素一组的通道值
                __m256 r, g, b, a;
            };
            inline void bilerpPremulAVX(const Texel8 (&t)[4],
                                        __m256 w1, __m256 w2, __m256 w3, __m256 w4,
                                        __m256& out_r, __m256& out_g, __m256& out_b, __m256& out_a) {
                // 预乘：rgb * alpha
                const __m256 pr0 = _mm256_mul_ps(t[0].r, t[0].a);
                const __m256 pr1 = _mm256_mul_ps(t[1].r, t[1].a);
                const __m256 pr2 = _mm256_mul_ps(t[2].r, t[2].a);
                const __m256 pr3 = _mm256_mul_ps(t[3].r, t[3].a);
                const __m256 pg0 = _mm256_mul_ps(t[0].g, t[0].a);
                const __m256 pg1 = _mm256_mul_ps(t[1].g, t[1].a);
                const __m256 pg2 = _mm256_mul_ps(t[2].g, t[2].a);
                const __m256 pg3 = _mm256_mul_ps(t[3].g, t[3].a);
                const __m256 pb0 = _mm256_mul_ps(t[0].b, t[0].a);
                const __m256 pb1 = _mm256_mul_ps(t[1].b, t[1].a);
                const __m256 pb2 = _mm256_mul_ps(t[2].b, t[2].a);
                const __m256 pb3 = _mm256_mul_ps(t[3].b, t[3].a);

                const __m256 s_pr = _mm256_fmadd_ps(pr0, w1, _mm256_fmadd_ps(pr1, w2, _mm256_fmadd_ps(pr2, w3, _mm256_mul_ps(pr3, w4))));
                const __m256 s_pg = _mm256_fmadd_ps(pg0, w1, _mm256_fmadd_ps(pg1, w2, _mm256_fmadd_ps(pg2, w3, _mm256_mul_ps(pg3, w4))));
                const __m256 s_pb = _mm256_fmadd_ps(pb0, w1, _mm256_fmadd_ps(pb1, w2, _mm256_fmadd_ps(pb2, w3, _mm256_mul_ps(pb3, w4))));
                const __m256 s_a  = _mm256_fmadd_ps(t[0].a, w1, _mm256_fmadd_ps(t[1].a, w2, _mm256_fmadd_ps(t[2].a, w3, _mm256_mul_ps(t[3].a, w4))));

                __m256 inv_a = _mm256_div_ps(_mm256_set1_ps(1.0f), _mm256_max_ps(s_a, _mm256_set1_ps(1.0f)));
                out_a = s_a;
                out_r = _mm256_mul_ps(s_pr, inv_a);
                out_g = _mm256_mul_ps(s_pg, inv_a);
                out_b = _mm256_mul_ps(s_pb, inv_a);
            }

            struct Texel4 {   // 4 个像素一组的通道值
                __m128 r, g, b, a;
            };
            inline void bilerpPremulSSE(const Texel4 (&t)[4],
                                        __m128 w1, __m128 w2, __m128 w3, __m128 w4,
                                        __m128& out_r, __m128& out_g, __m128& out_b, __m128& out_a) {
                const __m128 pr0 = _mm_mul_ps(t[0].r, t[0].a);
                const __m128 pr1 = _mm_mul_ps(t[1].r, t[1].a);
                const __m128 pr2 = _mm_mul_ps(t[2].r, t[2].a);
                const __m128 pr3 = _mm_mul_ps(t[3].r, t[3].a);
                const __m128 pg0 = _mm_mul_ps(t[0].g, t[0].a);
                const __m128 pg1 = _mm_mul_ps(t[1].g, t[1].a);
                const __m128 pg2 = _mm_mul_ps(t[2].g, t[2].a);
                const __m128 pg3 = _mm_mul_ps(t[3].g, t[3].a);
                const __m128 pb0 = _mm_mul_ps(t[0].b, t[0].a);
                const __m128 pb1 = _mm_mul_ps(t[1].b, t[1].a);
                const __m128 pb2 = _mm_mul_ps(t[2].b, t[2].a);
                const __m128 pb3 = _mm_mul_ps(t[3].b, t[3].a);

                const __m128 s_pr = _mm_fmadd_ps(pr0, w1, _mm_fmadd_ps(pr1, w2, _mm_fmadd_ps(pr2, w3, _mm_mul_ps(pr3, w4))));
                const __m128 s_pg = _mm_fmadd_ps(pg0, w1, _mm_fmadd_ps(pg1, w2, _mm_fmadd_ps(pg2, w3, _mm_mul_ps(pg3, w4))));
                const __m128 s_pb = _mm_fmadd_ps(pb0, w1, _mm_fmadd_ps(pb1, w2, _mm_fmadd_ps(pb2, w3, _mm_mul_ps(pb3, w4))));
                const __m128 s_a  = _mm_fmadd_ps(t[0].a, w1, _mm_fmadd_ps(t[1].a, w2, _mm_fmadd_ps(t[2].a, w3, _mm_mul_ps(t[3].a, w4))));

                const __m128 inv_a = _mm_div_ps(_mm_set1_ps(1.0f), _mm_max_ps(s_a, _mm_set1_ps(1.0f)));
                out_a = s_a;
                out_r = _mm_mul_ps(s_pr, inv_a);
                out_g = _mm_mul_ps(s_pg, inv_a);
                out_b = _mm_mul_ps(s_pb, inv_a);
            }
        }


        inline Color Blend(const Color& src, const Color& dst) {
            // 提取Alpha分量
            unsigned int srcAlpha = src.a;
            unsigned int dstAlpha = dst.a;

            // 计算混合后的总Alpha
            // 公式：out_alpha = src_alpha + dst_alpha * (1 - src_alpha/255)
            unsigned int outAlpha = srcAlpha + dstAlpha - (srcAlpha * dstAlpha) / 255;

            // 如果总Alpha为0，返回完全透明色
            if (outAlpha == 0) {
                return Color(0, 0, 0, 0);
            }

            // 计算混合后的RGB分量
            // 公式：color = (src * src_alpha + dst * dst_alpha * (1 - src_alpha/255)) / out_alpha
            unsigned int invSrcAlpha = 255 - srcAlpha;
            unsigned int dstWeight = dstAlpha * invSrcAlpha / 255;

            unsigned int red = src.r * srcAlpha + dst.r * dstWeight;
            unsigned int green = src.g * srcAlpha + dst.g * dstWeight;
            unsigned int blue = src.b * srcAlpha + dst.b * dstWeight;

            // 归一化并返回结果
            return Color(
                static_cast<unsigned char>(outAlpha),
                static_cast<unsigned char>(red / outAlpha),
                static_cast<unsigned char>(green / outAlpha),
                static_cast<unsigned char>(blue / outAlpha)
            );
        }
    }
}
