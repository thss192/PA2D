// Web platform layer: text rendering.
//
// GDI+ is replaced by the browser's Canvas2D (OffscreenCanvas inside the
// worker). That gives real system fonts, CJK shaping, italic/underline and
// rotation without shipping a font file or a rasteriser.
#include "../../pa2d/include/draw_text.h"
#include "web_abi.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <list>
#include <unordered_map>
#include <vector>
#include <vector>

namespace pa2d {

    // ------------------------------------------------------------------
    // FontStyle
    // ------------------------------------------------------------------
    const FontStyle FontStyle::Regular = FontStyle(0);
    const FontStyle FontStyle::Bold = FontStyle(1);
    const FontStyle FontStyle::Italic = FontStyle(2).italicAngle(15.0f);
    const FontStyle FontStyle::Underline = FontStyle(4);
    const FontStyle FontStyle::Strikeout = FontStyle(8);

    FontStyle::FontStyle(int styleBits) : styleBits_(styleBits) {}

    FontStyle FontStyle::italicAngle(float angle) const {
        FontStyle newStyle = *this;
        newStyle.italicAngle_ = angle;
        if (std::abs(angle) > 0.1f) newStyle.styleBits_ |= 2;
        return newStyle;
    }

    FontStyle FontStyle::rotation(float angle) const {
        FontStyle newStyle = *this;
        newStyle.rotationAngle_ = angle;
        return newStyle;
    }

    int FontStyle::getStyleBits() const { return styleBits_; }
    float FontStyle::getItalicAngle() const { return italicAngle_; }
    float FontStyle::getRotationAngle() const { return rotationAngle_; }

    bool FontStyle::isBold() const { return (styleBits_ & 1) != 0; }
    bool FontStyle::isItalic() const { return (styleBits_ & 2) != 0; }
    bool FontStyle::isUnderline() const { return (styleBits_ & 4) != 0; }
    bool FontStyle::isStrikeout() const { return (styleBits_ & 8) != 0; }

    FontStyle FontStyle::operator|(const FontStyle& other) const {
        FontStyle result;
        result.styleBits_ = styleBits_ | other.styleBits_;
        result.italicAngle_ = (other.italicAngle_ != 0.0f) ? other.italicAngle_ : italicAngle_;
        result.rotationAngle_ = (other.rotationAngle_ != 0.0f) ? other.rotationAngle_ : rotationAngle_;
        return result;
    }

    bool FontStyle::operator&(const FontStyle& other) const {
        return (styleBits_ & other.styleBits_) != 0;
    }

    bool FontStyle::operator==(const FontStyle& other) const {
        return styleBits_ == other.styleBits_ &&
               italicAngle_ == other.italicAngle_ &&
               rotationAngle_ == other.rotationAngle_;
    }

    // ------------------------------------------------------------------
    // Encoding switches
    // ------------------------------------------------------------------
    static TextEncoding g_encoding = TextEncoding::UTF8;
    TextEncoding textEncoding(TextEncoding newEncoding) {
        if (newEncoding != TextEncoding::CURRENT) g_encoding = newEncoding;
        return g_encoding;
    }
    TextEncoding getTextEncoding() { return g_encoding; }
    void setTextEncoding(TextEncoding encoding) { g_encoding = encoding; }
    void setTextAntialias(bool enable) {
        // Canvas2D 始终抗锯齿，无法像 GDI+ 那样关掉。
        static bool warned = false;
        if (!warned) {
            warned = true;
            web::log("setTextAntialias —— Web 端文字始终抗锯齿，此开关不生效");
        }
        (void)enable;
    }

    // ------------------------------------------------------------------
    // Helpers
    // ------------------------------------------------------------------
    static std::string toUtf8(const std::wstring& s) {
        std::string out;
        out.reserve(s.size() * 3);
        for (size_t i = 0; i < s.size(); ++i) {
            unsigned cp = (unsigned)s[i];
            // MSVC half-surrogate pairs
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
            } else if (cp < 0x10000) {
                out.push_back((char)(0xE0 | (cp >> 12)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            } else {
                out.push_back((char)(0xF0 | (cp >> 18)));
                out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back((char)(0x80 | (cp & 0x3F)));
            }
        }
        return out;
    }

    // Source-over blend of a white+alpha glyph bitmap tinted with `color`.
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
                // Canvas2D gives premultiplied-ish RGBA where the glyph is white:
                // coverage == alpha.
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

    // ------------------------------------------------------------------
    // Measurement
    // ------------------------------------------------------------------
    bool measureText(const std::wstring& text, int fontSize, const std::wstring& fontName,
                     const FontStyle& style, int& width, int& height) {
        return measureText(toUtf8(text), fontSize, toUtf8(fontName), style, width, height);
    }

    bool measureText(const std::string& text, int fontSize, const std::string& fontName,
                     const FontStyle& style, int& width, int& height) {
        if (text.empty()) { width = height = 0; return true; }
        return web::textMeasure(text.c_str(), fontName.c_str(), fontSize,
                                style.isBold() ? 1 : 0, style.isItalic() ? 1 : 0,
                                &width, &height);
    }

    int calculateFontSize(const std::wstring& text, float maxWidth, float maxHeight,
                          int preferredFontSize, const std::wstring& fontName, const FontStyle& style) {
        return calculateFontSize(toUtf8(text), maxWidth, maxHeight, preferredFontSize, toUtf8(fontName), style);
    }

    int calculateFontSize(const std::string& text, float maxWidth, float maxHeight,
                          int preferredFontSize, const std::string& fontName, const FontStyle& style) {
        int lo = 6, hi = preferredFontSize > 0 ? preferredFontSize : 16, best = 6;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            int w = 0, h = 0;
            if (!measureText(text, mid, fontName, style, w, h)) return preferredFontSize;
            if (w <= (int)maxWidth && h <= (int)maxHeight) { best = mid; lo = mid + 1; }
            else hi = mid - 1;
        }
        return best;
    }

    // ------------------------------------------------------------------
    // Drawing
    // ------------------------------------------------------------------
    static bool drawLine(Buffer& buffer, float x, float y, const std::string& utf8,
                         int fontSize, const Color& color, const FontStyle& style,
                         const std::string& fontName, int clipX, int clipY, int clipW, int clipH) {
        // [dsh] 命中缓存时只做一次 blend，跳过 fillText 与跨语言往返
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

    bool text(Buffer& buffer, float x, float y, const std::wstring& t, int fontSize,
              const Color& color, const FontStyle& style, const std::wstring& fontName) {
        return text(buffer, x, y, toUtf8(t), fontSize, color, style, toUtf8(fontName));
    }

    bool text(Buffer& buffer, float x, float y, const std::string& t, int fontSize,
              const Color& color, const FontStyle& style, const std::string& fontName) {
        return drawLine(buffer, x, y, t, fontSize, color, style, fontName, 0, 0, buffer.width, buffer.height);
    }

    bool textCentered(Buffer& buffer, float cx, float cy, const std::wstring& t, int fontSize,
                      const Color& color, const FontStyle& style, const std::wstring& fontName) {
        return textCentered(buffer, cx, cy, toUtf8(t), fontSize, color, style, toUtf8(fontName));
    }

    bool textCentered(Buffer& buffer, float cx, float cy, const std::string& t, int fontSize,
                      const Color& color, const FontStyle& style, const std::string& fontName) {
        int w = 0, h = 0;
        if (!measureText(t, fontSize, fontName, style, w, h)) return false;
        return drawLine(buffer, cx - w / 2.0f, cy - h / 2.0f, t, fontSize, color, style, fontName,
                        0, 0, buffer.width, buffer.height);
    }

    // Greedy wrap that works for both spaced Latin and unbroken CJK text.
    static std::vector<std::string> wrapText(const std::string& t, int fontSize,
                                             const std::string& fontName, const FontStyle& style,
                                             float maxWidth) {
        std::vector<std::string> lines;
        std::string line;
        size_t i = 0;
        while (i < t.size()) {
            // take one UTF-8 code point
            size_t len = 1;
            unsigned char c = (unsigned char)t[i];
            if ((c & 0xE0) == 0xC0) len = 2;
            else if ((c & 0xF0) == 0xE0) len = 3;
            else if ((c & 0xF8) == 0xF0) len = 4;
            if (i + len > t.size()) len = 1;
            std::string ch = t.substr(i, len);
            i += len;

            if (ch == "\n") { lines.push_back(line); line.clear(); continue; }
            std::string cand = line + ch;
            int w = 0, h = 0;
            measureText(cand, fontSize, fontName, style, w, h);
            if (w > (int)maxWidth && !line.empty()) {
                lines.push_back(line);
                line = ch;
            } else {
                line = cand;
            }
        }
        if (!line.empty()) lines.push_back(line);
        return lines;
    }

    bool textInRect(Buffer& buffer, float rx, float ry, float rw, float rh,
                    const std::wstring& t, int fontSize, const Color& color,
                    const FontStyle& style, const std::wstring& fontName) {
        return textInRect(buffer, rx, ry, rw, rh, toUtf8(t), fontSize, color, style, toUtf8(fontName));
    }

    bool textInRect(Buffer& buffer, float rx, float ry, float rw, float rh,
                    const std::string& t, int fontSize, const Color& color,
                    const FontStyle& style, const std::string& fontName) {
        auto lines = wrapText(t, fontSize, fontName, style, rw);
        int lw = 0, lh = 0;
        measureText("Ag", fontSize, fontName, style, lw, lh);
        float y = ry;
        for (auto& ln : lines) {
            if (y + lh > ry + rh) break;
            drawLine(buffer, rx, y, ln, fontSize, color, style, fontName,
                     (int)rx, (int)ry, (int)rw, (int)rh);
            y += lh;
        }
        return true;
    }

    bool textFitRect(Buffer& buffer, float rx, float ry, float rw, float rh,
                     const std::wstring& t, int preferredFontSize, const Color& color,
                     const FontStyle& style, const std::wstring& fontName) {
        return textFitRect(buffer, rx, ry, rw, rh, toUtf8(t), preferredFontSize, color, style, toUtf8(fontName));
    }

    bool textFitRect(Buffer& buffer, float rx, float ry, float rw, float rh,
                     const std::string& t, int preferredFontSize, const Color& color,
                     const FontStyle& style, const std::string& fontName) {
        int size = preferredFontSize > 0 ? preferredFontSize : 16;
        for (; size >= 6; --size) {
            auto lines = wrapText(t, size, fontName, style, rw);
            int lw = 0, lh = 0;
            measureText("Ag", size, fontName, style, lw, lh);
            if ((int)lines.size() * lh <= (int)rh) {
                bool widest = true;
                for (auto& ln : lines) {
                    int w = 0, h = 0;
                    measureText(ln, size, fontName, style, w, h);
                    if (w > (int)rw) { widest = false; break; }
                }
                if (widest) {
                    float y = ry;
                    for (auto& ln : lines) {
                        if (y + lh > ry + rh) break;
                        drawLine(buffer, rx, y, ln, size, color, style, fontName,
                                 (int)rx, (int)ry, (int)rw, (int)rh);
                        y += lh;
                    }
                    return true;
                }
            }
        }
        return false;
    }

} // namespace pa2d