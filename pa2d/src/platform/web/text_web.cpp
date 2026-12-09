// [dsh] 文字渲染的 Web 后端（Canvas2D via OffscreenCanvas）。
//
// 分工：
//   pa2d/src/draw_text.cpp               跨平台：编码转换、换行、居中、自适应字号
//   pa2d/src/platform/web/text_web.cpp   平台：字形光栅化 + 度量 + 缓存（本文件）
//
// 迁移前这里自己实现了一套 textCentered/textInRect/textFitRect，与桌面端行为不同
// （不拆行、textInRect 左对齐）。现在排版统一由跨平台层负责，本文件只提供
// text_backend 要求的 measure() 与 draw() 两个原语。
#include "draw_text.h"          // 靠 -I pa2d/include 解析，不依赖目录层级
#include "text_backend.h"       // 靠 -I pa2d/src 解析
#include "web_abi.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <list>
#include <unordered_map>
#include <vector>

namespace pa2d {

    static std::string toUtf8(const std::wstring& s) {
        std::string out;
        out.reserve(s.size() * 3);
        for (size_t i = 0; i < s.size(); ++i) {
            unsigned cp = (unsigned)s[i];
            // 处理 UTF-16 代理对
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size()) {
                unsigned lo = (unsigned)s[i + 1];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    ++i;
                }
            }
            if (cp < 0x80) out.push_back((char)cp);
            else if (cp < 0x800) {
                out.push_back((char)(0xC0 | (cp >> 6)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
            else if (cp < 0x10000) {
                out.push_back((char)(0xE0 | (cp >> 12)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
            else {
                out.push_back((char)(0xF0 | (cp >> 18)));
                out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
        }
        return out;
    }

    // 把白色 + alpha 的字形位图按 color 做 source-over 混合
    static void blendGlyph(Buffer& buf, int dx, int dy, const uint8_t* src, int sw, int sh,
                           const Color& color, int clipX, int clipY, int clipW, int clipH) {
        const float ca = color.a / 255.0f;
        for (int y = 0; y < sh; ++y) {
            int ty = dy + y;
            if (ty < 0 || ty >= buf.height) continue;
            if (ty < clipY || ty >= clipY + clipH) continue;
            for (int x = 0; x < sw; ++x) {
                int tx = dx + x;
                if (tx < 0 || tx >= buf.width) continue;
                if (tx < clipX || tx >= clipX + clipW) continue;
                float cov = src[(y * sw + x) * 4 + 3] / 255.0f * ca;
                if (cov <= 0.0f) continue;
                Color& d = buf.color[ty * buf.width + tx];
                float da = d.a / 255.0f;
                float oa = cov + da * (1.0f - cov);
                if (oa <= 0.0f) continue;
                auto mix = [&](uint8_t sc, uint8_t dc) {
                    float v = (sc * cov + dc * da * (1.0f - cov)) / oa;
                    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
                };
                d.r = mix(color.r, d.r);
                d.g = mix(color.g, d.g);
                d.b = mix(color.b, d.b);
                d.a = (uint8_t)(oa * 255.0f);
            }
        }
    }

    static bool rasterLine(const std::string& utf8, const char* fontName, int fontSize,
                           const FontStyle& style, uint8_t** out, int* w, int* h) {
        if (utf8.empty()) return false;
        return web::textRaster(utf8.c_str(), fontName, fontSize,
                               style.isBold() ? 1 : 0, style.isItalic() ? 1 : 0,
                               style.isUnderline() ? 1 : 0, style.isStrikeout() ? 1 : 0,
                               style.getRotationAngle(), out, w, h);
    }

    // ------------------------------------------------------------------
    // [dsh] 字形缓存
    //
    // 原来每画一次文字都要走一遍 fillText + getImageData（跨到 JS 再拷回来），
    // 每帧二十多段文字的示例（tour）因此只有 16-18 fps。
    // rasterLine 产出的是「与颜色无关的覆盖掩码」（颜色在 blendGlyph 里才乘），
    // 所以同一串文字在样式不变时可以反复复用，换颜色不影响命中。
    // ------------------------------------------------------------------
    namespace {
        struct CachedGlyph { std::vector<uint8_t> px; int w = 0, h = 0; };

        std::unordered_map<std::string, CachedGlyph> g_glyphCache;
        std::list<std::string> g_glyphOrder;          // 简单 FIFO，够用且没有额外开销
        std::size_t g_glyphBytes = 0;
        const std::size_t kGlyphCacheLimit = 8u << 20;  // 8 MB 上限

        std::string glyphKey(const std::string& utf8, const char* font, int size,
                             const FontStyle& st) {
            std::string k;
            k.reserve(utf8.size() + 48);
            k += utf8;                                  k += '\x1f';
            k += font ? font : "";                      k += '\x1f';
            k += std::to_string(size);                  k += '\x1f';
            int bits = (st.isBold() ? 1 : 0) | (st.isItalic() ? 2 : 0)
                     | (st.isUnderline() ? 4 : 0) | (st.isStrikeout() ? 8 : 0);
            k += std::to_string(bits);                  k += '\x1f';
            k += std::to_string((int)std::lround(st.getRotationAngle() * 10.0f));
            return k;
        }

        void evictGlyphs() {
            while (g_glyphBytes > kGlyphCacheLimit && !g_glyphOrder.empty()) {
                const std::string victim = g_glyphOrder.front();
                g_glyphOrder.pop_front();
                auto it = g_glyphCache.find(victim);
                if (it == g_glyphCache.end()) continue;   // 已被淘汰过
                g_glyphBytes -= it->second.px.size();
                g_glyphCache.erase(it);
            }
        }
    }

    static bool drawLine(Buffer& buffer, float x, float y, const std::string& utf8,
                         int fontSize, const Color& color, const FontStyle& style,
                         const std::string& fontName, int clipX, int clipY, int clipW, int clipH) {
        const std::string key = glyphKey(utf8, fontName.c_str(), fontSize, style);

        auto it = g_glyphCache.find(key);
        if (it == g_glyphCache.end()) {
            uint8_t* raw = nullptr;
            int w = 0, h = 0;
            if (!rasterLine(utf8, fontName.c_str(), fontSize, style, &raw, &w, &h)) return false;
            CachedGlyph g;
            g.w = w; g.h = h;
            g.px.assign(raw, raw + (std::size_t)w * h * 4);
            free(raw);
            const std::size_t bytes = g.px.size();
            it = g_glyphCache.emplace(key, std::move(g)).first;
            g_glyphBytes += bytes;
            g_glyphOrder.push_back(key);
            evictGlyphs();
        }

        const CachedGlyph& g = it->second;
        blendGlyph(buffer, (int)std::lround(x), (int)std::lround(y),
                   g.px.data(), g.w, g.h, color, clipX, clipY, clipW, clipH);
        return true;
    }

    // ==================== 后端接口实现 ====================

    namespace text_backend {

        bool init() { return true; }

        void shutdown() {
            g_glyphCache.clear();
            g_glyphOrder.clear();
            g_glyphBytes = 0;
        }

        void setAntialias(bool enable) {
            // Canvas2D 始终抗锯齿，无法像 GDI+ 那样关掉。
            static bool warned = false;
            if (!warned) {
                warned = true;
                web::log("setTextAntialias —— Web 端文字始终抗锯齿，此开关不生效");
            }
            (void)enable;
        }

        bool measure(const std::wstring& text, int fontSize,
                     const std::wstring& fontName, const FontStyle& style,
                     int* width, int* height) {

            if (width) *width = 0;
            if (height) *height = 0;
            if (text.empty() || fontSize <= 0) return false;

            return web::textMeasure(toUtf8(text).c_str(), toUtf8(fontName).c_str(), fontSize,
                                    style.isBold() ? 1 : 0, style.isItalic() ? 1 : 0,
                                    width, height);
        }

        bool draw(Buffer& buffer, const std::wstring& text, float x, float y,
                  float rotCenterX, float rotCenterY, const Color& color,
                  int fontSize, const std::wstring& fontName, const FontStyle& style) {

            // 旋转由 Canvas2D 在光栅化阶段完成（web::textRaster 的 rot 参数），
            // 所以这里只需要按 (x, y) 放置，无需再按旋转中心变换。
            (void)rotCenterX;
            (void)rotCenterY;

            if (!buffer.isValid() || text.empty() || color.a == 0) return false;
            return drawLine(buffer, x, y, toUtf8(text), fontSize, color, style,
                            toUtf8(fontName), 0, 0, buffer.width, buffer.height);
        }

    } // namespace text_backend

} // namespace pa2d