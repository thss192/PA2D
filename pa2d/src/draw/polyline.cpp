#include"../include/draw.h"
#include"internal/blend_utils.h"

using namespace pa2d::utils;
using namespace pa2d::utils::simd;

namespace pa2d {

    namespace {
        // [dsh] 线段预处理：把逐像素重复计算的东西（方向、长度倒数、自身包围盒）
        // 提前算好。原实现对每个像素、每条线段都重算一遍。
        struct Seg {
            Point p0, p1;
            float dx, dy, invLenSq;
            float bMinX, bMaxX, bMinY, bMaxY;
        };
    }

    void polyline(
        pa2d::Buffer& buffer,
        const std::vector<pa2d::Point>& points,
        const pa2d::Color& color,
        float strokeWidth,
        bool closed
    ) {
        if (!buffer.isValid() || color.a == 0 || strokeWidth <= 0 || points.size() < 2) return;

        const float colorAlpha_01 = color.a * (1.0f / 255.0f);
        const float halfWidth = strokeWidth * 0.5f;

        // 使用全局常量
        const float antialiasRange = 1.0f;  // 对应 ANTIALIAS_RANGE
        const float outerEdge = halfWidth + antialiasRange * 0.5f;   // [dsh] 与 line 保持一致

        if (outerEdge <= 0.0f) return;

        // 计算整个折线的包围盒
        Point minPt = points[0];
        Point maxPt = points[0];

        for (const auto& pt : points) {
            minPt.x = std::min(minPt.x, pt.x);
            minPt.y = std::min(minPt.y, pt.y);
            maxPt.x = std::max(maxPt.x, pt.x);
            maxPt.y = std::max(maxPt.y, pt.y);
        }

        // 扩展包围盒考虑线宽和抗锯齿
        int minX = static_cast<int>(std::floor(minPt.x - outerEdge));
        int maxX = static_cast<int>(std::ceil(maxPt.x + outerEdge));
        int minY = static_cast<int>(std::floor(minPt.y - outerEdge));
        int maxY = static_cast<int>(std::ceil(maxPt.y + outerEdge));

        // 裁剪到缓冲区
        minX = std::max(0, minX);
        maxX = std::min(buffer.width - 1, maxX);
        minY = std::max(0, minY);
        maxY = std::min(buffer.height - 1, maxY);

        if (minX > maxX || minY > maxY) return;

        // 准备线段数据（含预计算的包围盒）
        std::vector<Seg> segments;
        segments.reserve(points.size());
        for (size_t i = 0; i < points.size() - 1; ++i) {
            segments.push_back({ points[i], points[i + 1], 0, 0, 0, 0, 0, 0, 0 });
        }
        if (closed && points.size() >= 3) {
            segments.push_back({ points.back(), points.front(), 0, 0, 0, 0, 0, 0, 0 });
        }

        for (auto& s : segments) {
            s.dx = s.p1.x - s.p0.x;
            s.dy = s.p1.y - s.p0.y;
            const float length_sq = s.dx * s.dx + s.dy * s.dy;
            s.invLenSq = (length_sq < 0.0001f) ? 0.0f : (1.0f / length_sq);
            s.bMinX = std::min(s.p0.x, s.p1.x);
            s.bMaxX = std::max(s.p0.x, s.p1.x);
            s.bMinY = std::min(s.p0.y, s.p1.y);
            s.bMaxY = std::max(s.p0.y, s.p1.y);
        }

        // 预计算 SIMD 常量 - 只保留需要计算的动态变量
        const __m256 v_outerEdge = _mm256_set1_ps(outerEdge);
        const __m256 srcR_avx = _mm256_set1_ps(color.r * (1.0f / 255.0f));
        const __m256 srcG_avx = _mm256_set1_ps(color.g * (1.0f / 255.0f));
        const __m256 srcB_avx = _mm256_set1_ps(color.b * (1.0f / 255.0f));
        const __m256 srcA_avx = _mm256_set1_ps(colorAlpha_01);

        const __m128 v_outerEdge_sse = _mm_set1_ps(outerEdge);
        const __m128 srcR_sse = _mm_set1_ps(color.r * (1.0f / 255.0f));
        const __m128 srcG_sse = _mm_set1_ps(color.g * (1.0f / 255.0f));
        const __m128 srcB_sse = _mm_set1_ps(color.b * (1.0f / 255.0f));
        const __m128 srcA_sse = _mm_set1_ps(colorAlpha_01);

        // [dsh] 每行的候选线段：只保留 y 方向与该行相交（含线宽与抗锯齿余量）的线段。
        // 原实现对每个像素遍历全部线段，一条 128 段的折线因此慢到 0.8 Mpx/s。
        std::vector<const Seg*> rowSegs;
        rowSegs.reserve(segments.size());

        for (int y = minY; y <= maxY; ++y) {
            const float fy = static_cast<float>(y) + 0.5f;

            rowSegs.clear();
            for (const auto& s : segments) {
                if (s.invLenSq == 0.0f) continue;                     // 退化线段
                if (fy < s.bMinY - outerEdge) continue;
                if (fy > s.bMaxY + outerEdge) continue;
                rowSegs.push_back(&s);
            }
            if (rowSegs.empty()) continue;

            const __m256 v_fy_avx = _mm256_set1_ps(fy);
            const __m128 v_fy_sse = _mm_set1_ps(fy);
            pa2d::Color* row = &buffer.at(0, y);

            int x = minX;

            // AVX2 处理 (8像素)
            for (; x <= maxX - 7; x += 8) {
                __m256i xBase = _mm256_setr_epi32(x, x + 1, x + 2, x + 3, x + 4, x + 5, x + 6, x + 7);
                __m256 v_fx = _mm256_add_ps(_mm256_cvtepi32_ps(xBase), HALF_PIXEL_256);

                __m256 finalAlpha = _mm256_setzero_ps();

                // 本组覆盖的 x 范围，用于跳过整段都不沾的线段
                const float groupMinX = static_cast<float>(x) + 0.5f - outerEdge;
                const float groupMaxX = static_cast<float>(x + 7) + 0.5f + outerEdge;

                // 对每个候选线段计算贡献
                for (const Seg* sp : rowSegs) {
                    if (sp->bMaxX < groupMinX || sp->bMinX > groupMaxX) continue;

                    const __m256 lineX0 = _mm256_set1_ps(sp->p0.x);
                    const __m256 lineY0 = _mm256_set1_ps(sp->p0.y);
                    const __m256 lineDx = _mm256_set1_ps(sp->dx);
                    const __m256 lineDy = _mm256_set1_ps(sp->dy);
                    const __m256 v_inv_length_sq = _mm256_set1_ps(sp->invLenSq);

                    // 计算到当前线段的最小距离
                    __m256 px = _mm256_sub_ps(v_fx, lineX0);
                    __m256 py = _mm256_sub_ps(v_fy_avx, lineY0);
                    __m256 dot = _mm256_add_ps(_mm256_mul_ps(px, lineDx), _mm256_mul_ps(py, lineDy));
                    __m256 t = _mm256_mul_ps(dot, v_inv_length_sq);
                    t = _mm256_max_ps(ZERO_256, _mm256_min_ps(ONE_256, t));
                    __m256 closestX = _mm256_add_ps(lineX0, _mm256_mul_ps(t, lineDx));
                    __m256 closestY = _mm256_add_ps(lineY0, _mm256_mul_ps(t, lineDy));
                    __m256 distX = _mm256_sub_ps(v_fx, closestX);
                    __m256 distY = _mm256_sub_ps(v_fy_avx, closestY);
                    __m256 distSq = _mm256_add_ps(_mm256_mul_ps(distX, distX), _mm256_mul_ps(distY, distY));

                    __m256 dist = _mm256_sqrt_ps(distSq);

                    // [dsh] 与 line 同一约定：intensity = (outerEdge - dist) / AA
                    __m256 intensity = _mm256_mul_ps(_mm256_sub_ps(v_outerEdge, dist), _mm256_rcp_ps(ANTIALIAS_RANGE_256));
                    __m256 segmentAlpha = _mm256_max_ps(ZERO_256, _mm256_min_ps(ONE_256, intensity));

                    // 合并alpha：取最大值（避免重叠区域过度变暗）
                    finalAlpha = _mm256_max_ps(finalAlpha, segmentAlpha);
                }

                // 应用混合
                __m256 mask = _mm256_cmp_ps(finalAlpha, ZERO_256, _CMP_GT_OQ);
                if (!_mm256_testz_ps(mask, mask)) {
                    __m256 combinedAlpha = _mm256_mul_ps(finalAlpha, srcA_avx);
                    __m256i dest = _mm256_loadu_si256((__m256i*) & row[x]);

                    __m256i rgba = blend_pixels_avx(
                        combinedAlpha, dest,
                        srcR_avx, srcG_avx, srcB_avx
                    );

                    rgba = _mm256_blendv_epi8(dest, rgba, _mm256_castps_si256(mask));
                    _mm256_storeu_si256((__m256i*) & row[x], rgba);
                }
            }

            // SSE 处理 (4像素)
            for (; x <= maxX - 3; x += 4) {
                __m128i xBase = _mm_setr_epi32(x, x + 1, x + 2, x + 3);
                __m128 v_fx = _mm_add_ps(_mm_cvtepi32_ps(xBase), HALF_PIXEL_128);

                __m128 finalAlpha = _mm_setzero_ps();

                const float groupMinX = static_cast<float>(x) + 0.5f - outerEdge;
                const float groupMaxX = static_cast<float>(x + 3) + 0.5f + outerEdge;

                for (const Seg* sp : rowSegs) {
                    if (sp->bMaxX < groupMinX || sp->bMinX > groupMaxX) continue;

                    const __m128 lineX0 = _mm_set1_ps(sp->p0.x);
                    const __m128 lineY0 = _mm_set1_ps(sp->p0.y);
                    const __m128 lineDx = _mm_set1_ps(sp->dx);
                    const __m128 lineDy = _mm_set1_ps(sp->dy);
                    const __m128 v_inv_length_sq = _mm_set1_ps(sp->invLenSq);

                    __m128 px = _mm_sub_ps(v_fx, lineX0);
                    __m128 py = _mm_sub_ps(v_fy_sse, lineY0);
                    __m128 dot = _mm_add_ps(_mm_mul_ps(px, lineDx), _mm_mul_ps(py, lineDy));
                    __m128 t = _mm_mul_ps(dot, v_inv_length_sq);
                    t = _mm_max_ps(ZERO_128, _mm_min_ps(ONE_128, t));
                    __m128 closestX = _mm_add_ps(lineX0, _mm_mul_ps(t, lineDx));
                    __m128 closestY = _mm_add_ps(lineY0, _mm_mul_ps(t, lineDy));
                    __m128 distX = _mm_sub_ps(v_fx, closestX);
                    __m128 distY = _mm_sub_ps(v_fy_sse, closestY);
                    __m128 distSq = _mm_add_ps(_mm_mul_ps(distX, distX), _mm_mul_ps(distY, distY));

                    __m128 dist = _mm_sqrt_ps(distSq);

                    __m128 intensity = _mm_mul_ps(_mm_sub_ps(v_outerEdge_sse, dist), _mm_rcp_ps(ANTIALIAS_RANGE_128));
                    __m128 segmentAlpha = _mm_max_ps(ZERO_128, _mm_min_ps(ONE_128, intensity));

                    finalAlpha = _mm_max_ps(finalAlpha, segmentAlpha);
                }

                __m128 mask = _mm_cmpgt_ps(finalAlpha, ZERO_128);
                if (_mm_movemask_ps(mask)) {
                    __m128 combinedAlpha = _mm_mul_ps(finalAlpha, srcA_sse);
                    __m128i dest = _mm_loadu_si128((__m128i*) & row[x]);

                    __m128i rgba = blend_pixels_sse(
                        combinedAlpha, dest,
                        srcR_sse, srcG_sse, srcB_sse
                    );

                    rgba = _mm_blendv_epi8(dest, rgba, _mm_castps_si128(mask));
                    _mm_storeu_si128((__m128i*) & row[x], rgba);
                }
            }

            // 标量处理（剩余像素）
            for (; x <= maxX; ++x) {
                const float fx = static_cast<float>(x) + 0.5f;
                float maxAlpha = 0.0f;

                for (const Seg* sp : rowSegs) {
                    if (sp->bMaxX + outerEdge < fx || sp->bMinX - outerEdge > fx) continue;

                    const float px = fx - sp->p0.x;
                    const float py = fy - sp->p0.y;
                    float t = (px * sp->dx + py * sp->dy) * sp->invLenSq;
                    t = std::max(0.0f, std::min(1.0f, t));

                    const float closestX = sp->p0.x + t * sp->dx;
                    const float closestY = sp->p0.y + t * sp->dy;
                    const float ddx = fx - closestX;
                    const float ddy = fy - closestY;
                    const float dist = std::sqrt(ddx * ddx + ddy * ddy);

                    const float intensity = (outerEdge - dist) / antialiasRange;
                    if (intensity > maxAlpha) maxAlpha = intensity;
                }

                if (maxAlpha > 0.0f) {
                    if (maxAlpha > 1.0f) maxAlpha = 1.0f;
                    pa2d::Color& dest = row[x];
                    pa2d::Color src = color;
                    src.a = static_cast<uint8_t>(colorAlpha_01 * maxAlpha * 255.0f);
                    row[x] = Blend(src, dest);
                }
            }
        }
    }

} // namespace pa2d