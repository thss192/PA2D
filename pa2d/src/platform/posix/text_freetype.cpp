// [dsh] 文字渲染的 POSIX（Linux）后端 —— FreeType + fontconfig。
//
// 分工与 Windows 一致：
//   pa2d/src/draw_text.cpp        跨平台：编码转换、换行、居中、自适应字号
//   pa2d/src/platform/posix/text_freetype.cpp   平台：字体查找、度量、光栅化（本文件）
//
// 字号语义与桌面端对齐：fontSize 即像素高度（FT_Set_Pixel_Sizes），
// 文字左上角对齐 (x, y) 时基线在 y + ascender 处。
//
// v1 限制（会在 stderr 明确提示，不静默失效）：
//   - 不支持文字旋转（FontStyle::rotation），遇到时按 0 度绘制并提示一次
//   - 字体族按 fontconfig 匹配；缺少字形时回退到中文无衬线字体
#include "../../../include/draw_text.h"
#include "../../text_backend.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <fontconfig/fontconfig.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

namespace pa2d {

    namespace {

        FT_Library g_lib = nullptr;

        struct FontKey {
            std::string family;
            int  px = 0;
            bool bold = false;
            bool italic = false;

            bool operator==(const FontKey& o) const {
                return px == o.px && bold == o.bold && italic == o.italic && family == o.family;
            }
        };

        struct FontKeyHash {
            size_t operator()(const FontKey& k) const {
                size_t h = std::hash<std::string>{}(k.family);
                h ^= (size_t)k.px * 2654435761u;
                h ^= (k.bold ? 0x10 : 0) ^ (k.italic ? 0x20 : 0);
                return h;
            }
        };

        // fontconfig 匹配字体文件。找不到时返回空串。
        std::string resolveFontFile(const std::string& family, bool bold, bool italic) {
            if (!FcInit()) return std::string();
            FcPattern* pat = FcPatternCreate();
            if (!pat) return std::string();
            FcPatternAddString(pat, FC_FAMILY, (const FcChar8*)family.c_str());
            if (bold)   FcPatternAddInteger(pat, FC_WEIGHT, FC_WEIGHT_BOLD);
            if (italic) FcPatternAddInteger(pat, FC_SLANT, FC_SLANT_ITALIC);
            FcConfigSubstitute(nullptr, pat, FcMatchPattern);
            FcDefaultSubstitute(pat);

            FcResult res = FcResultNoMatch;
            FcPattern* match = FcFontMatch(nullptr, pat, &res);
            std::string path;
            if (match) {
                FcChar8* file = nullptr;
                if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file) {
                    path = (const char*)file;
                }
                FcPatternDestroy(match);
            }
            FcPatternDestroy(pat);
            return path;
        }

        struct FaceSlot {
            FT_Face face = nullptr;
        };

        std::unordered_map<FontKey, FaceSlot, FontKeyHash> g_faces;
        FT_Face g_cjkFallback = nullptr;      // 主字体缺字形时的回退

        FT_Face openFace(const FontKey& key) {
            auto it = g_faces.find(key);
            if (it != g_faces.end()) return it->second.face;

            std::string file = resolveFontFile(key.family, key.bold, key.italic);
            FT_Face face = nullptr;
            if (!file.empty()) {
                if (FT_New_Face(g_lib, file.c_str(), 0, &face) != 0) face = nullptr;
            }
            if (!face) {
                // 家族名匹配不到时退回默认无衬线，避免整段文字直接消失
                file = resolveFontFile("sans-serif", key.bold, key.italic);
                if (!file.empty() && FT_New_Face(g_lib, file.c_str(), 0, &face) != 0) face = nullptr;
            }
            g_faces.emplace(key, FaceSlot{ face });
            return face;
        }

        FT_Face cjkFallback() {
            if (g_cjkFallback) return g_cjkFallback;
            // 中文等无空格文字需要 CJK 字体；服务器上一般装了 Noto CJK 或文泉驿
            const char* candidates[] = { "Noto Sans CJK SC", "WenQuanYi Zen Hei",
                                         "Source Han Sans SC", "Droid Sans Fallback" };
            for (const char* name : candidates) {
                std::string file = resolveFontFile(name, false, false);
                if (file.empty()) continue;
                FT_Face f = nullptr;
                if (FT_New_Face(g_lib, file.c_str(), 0, &f) == 0) {
                    g_cjkFallback = f;
                    return f;
                }
            }
            return nullptr;
        }

        // 取某个码点对应的字形；主字体没有就试 CJK 回退字体
        FT_Face faceFor(FT_Face primary, unsigned cp, FT_UInt* glyphIndex) {
            FT_UInt gi = FT_Get_Char_Index(primary, cp);
            if (gi) { *glyphIndex = gi; return primary; }
            FT_Face fb = cjkFallback();
            if (fb) {
                gi = FT_Get_Char_Index(fb, cp);
                if (gi) { *glyphIndex = gi; return fb; }
            }
            *glyphIndex = 0;
            return primary;
        }

        // 把 std::wstring 拆成码点（Linux 上 wchar_t 是 32 位，直接就是码点）
        unsigned codepointAt(const std::wstring& s, size_t& i) {
            unsigned cp = (unsigned)s[i];
            ++i;
            if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDBFF && i < s.size()) {
                unsigned lo = (unsigned)s[i];
                if (lo >= 0xDC00 && lo <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    ++i;
                }
            }
            return cp;
        }

    } // namespace

    namespace text_backend {

        bool init() {
            if (g_lib) return true;
            return FT_Init_FreeType(&g_lib) == 0;
        }

        void shutdown() {
            for (auto& kv : g_faces) {
                if (kv.second.face) FT_Done_Face(kv.second.face);
            }
            g_faces.clear();
            if (g_cjkFallback) { FT_Done_Face(g_cjkFallback); g_cjkFallback = nullptr; }
            if (g_lib) { FT_Done_FreeType(g_lib); g_lib = nullptr; }
        }

        void setAntialias(bool enable) {
            // FreeType 的灰度光栅本身就是抗锯齿；关闭时退化为二值覆盖
            static bool warned = false;
            if (!enable && !warned) {
                warned = true;
                std::fprintf(stderr, "[pa2d] setTextAntialias(false) 在 Linux 上不生效（FreeType 始终灰度光栅）\n");
            }
            (void)enable;
        }

        bool measure(const std::wstring& text, int fontSize,
                     const std::wstring& fontName, const FontStyle& style,
                     int* width, int* height) {

            if (width) *width = 0;
            if (height) *height = 0;
            if (text.empty() || fontSize <= 0) return false;
            if (!init()) return false;

            FontKey key{ std::string(fontName.begin(), fontName.end()), fontSize,
                         style.isBold(), style.isItalic() };
            FT_Face face = openFace(key);
            if (!face) return false;
            FT_Set_Pixel_Sizes(face, 0, (FT_UInt)fontSize);

            long advance = 0;
            size_t i = 0;
            while (i < text.size()) {
                unsigned cp = codepointAt(text, i);
                FT_UInt gi = 0;
                FT_Face use = faceFor(face, cp, &gi);
                if (!gi) continue;
                if (use != face) FT_Set_Pixel_Sizes(use, 0, (FT_UInt)fontSize);
                if (FT_Load_Glyph(use, gi, FT_LOAD_DEFAULT) == 0) {
                    advance += use->glyph->advance.x >> 6;
                }
            }

            const long asc = face->size->metrics.ascender >> 6;
            const long desc = -(face->size->metrics.descender >> 6);

            if (width) *width = (int)advance;
            if (height) *height = (int)(asc + desc);
            return true;
        }

        bool draw(Buffer& buffer, const std::wstring& text, float x, float y,
                  float rotCenterX, float rotCenterY, const Color& color,
                  int fontSize, const std::wstring& fontName, const FontStyle& style) {

            if (!buffer.isValid() || text.empty() || color.a == 0) return false;
            if (!init()) return false;

            if (style.getRotationAngle() != 0.0f) {
                static bool warned = false;
                if (!warned) {
                    warned = true;
                    std::fprintf(stderr, "[pa2d] Linux 后端暂不支持文字旋转，已按 0 度绘制\n");
                }
            }
            (void)rotCenterX;
            (void)rotCenterY;

            FontKey key{ std::string(fontName.begin(), fontName.end()), fontSize,
                         style.isBold(), style.isItalic() };
            FT_Face face = openFace(key);
            if (!face) return false;
            FT_Set_Pixel_Sizes(face, 0, (FT_UInt)fontSize);

            const float baseline = y + (float)(face->size->metrics.ascender >> 6);
            float penX = x;

            size_t i = 0;
            while (i < text.size()) {
                unsigned cp = codepointAt(text, i);
                FT_UInt gi = 0;
                FT_Face use = faceFor(face, cp, &gi);
                if (!gi) continue;
                if (use != face) FT_Set_Pixel_Sizes(use, 0, (FT_UInt)fontSize);

                if (FT_Load_Glyph(use, gi, FT_LOAD_DEFAULT) != 0) continue;
                if (FT_Render_Glyph(use->glyph, FT_RENDER_MODE_NORMAL) != 0) continue;

                const FT_Bitmap& bm = use->glyph->bitmap;
                const int left = (int)std::lround(penX) + use->glyph->bitmap_left;
                const int top = (int)std::lround(baseline) - use->glyph->bitmap_top;
                const float ca = color.a / 255.0f;

                for (unsigned row = 0; row < bm.rows; ++row) {
                    int ty = top + (int)row;
                    if (ty < 0 || ty >= buffer.height) continue;
                    const unsigned char* src = bm.buffer + (size_t)row * bm.pitch;
                    for (unsigned col = 0; col < bm.width; ++col) {
                        int tx = left + (int)col;
                        if (tx < 0 || tx >= buffer.width) continue;
                        float cov = src[col] / 255.0f * ca;
                        if (cov <= 0.0f) continue;

                        Color& d = buffer.color[(size_t)ty * buffer.width + tx];
                        const float da = d.a / 255.0f;
                        const float oa = cov + da * (1.0f - cov);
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

                penX += (float)(use->glyph->advance.x >> 6);
            }
            return true;
        }

    } // namespace text_backend
} // namespace pa2d