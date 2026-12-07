// [dsh] 文字渲染的跨平台层：编码转换 + 排版。
//
// 这里只做「文字落在哪」，不碰「字形怎么画」——光栅化交给 text_backend。
// 居中、按行拆分、自适应字号全在这一份代码里，因此各平台排版结果一致。
#include "../include/draw_text.h"
#include "text_backend.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cstdlib>
#include <cwchar>
#endif

namespace pa2d {

    TextEncoding textEncoding(TextEncoding newEncoding) {
        // 窄字符串的默认解释方式随平台不同：
        //   Windows  → ANSI（中文系统即 GBK），与 GDI+ 的默认一致
        //   其它平台 → UTF-8（Linux/macOS 的原生窄字符编码，浏览器同理）
        // 构建系统也可用 PA2D_TEXT_ENCODING_DEFAULT_UTF8 强制指定。
#if defined(PA2D_TEXT_ENCODING_DEFAULT_UTF8) || !defined(_WIN32)
        static TextEncoding encoding = TextEncoding::UTF8;
#else
        static TextEncoding encoding = TextEncoding::ANSI;
#endif
        if (newEncoding != TextEncoding::CURRENT) {
            encoding = newEncoding;
        }
        return encoding;
    }

    TextEncoding getTextEncoding() {
        return textEncoding(TextEncoding::CURRENT);
    }

    void setTextEncoding(TextEncoding encoding) {
        textEncoding(encoding);
    }

    void setTextAntialias(bool enable) {
        text_backend::setAntialias(enable);
    }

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

    namespace internal {

        // ANSI 窄字符 = 系统代码页。Windows 用 CP_ACP，
        // 其他平台用当前 locale（由 setlocale 决定，默认 "C"）。
        std::wstring to_wstring_ansi(const std::string& str) {
            if (str.empty()) return L"";
#ifdef _WIN32
            int len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
            if (len == 0) return L"";
            std::wstring res(len - 1, 0);
            MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, &res[0], len);
            return res;
#else
            std::mbstate_t state{};
            const char* src = str.c_str();
            std::size_t len = std::mbsrtowcs(nullptr, &src, 0, &state);
            if (len == (std::size_t)-1) return L"";
            state = std::mbstate_t{};
            src = str.c_str();
            std::wstring res(len, 0);
            std::mbsrtowcs(&res[0], &src, len, &state);
            return res;
#endif
        }

        std::wstring to_wstring_utf8(const std::string& str) {
            if (str.empty()) return L"";
#ifdef _WIN32
            int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, NULL, 0);
            if (len == 0) return L"";
            std::wstring res(len - 1, 0);
            MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &res[0], len);
            return res;
#else
            // 手工解 UTF-8：不依赖 locale，行为与 Windows 版一致（非法序列跳过）
            std::wstring out;
            out.reserve(str.size());
            const unsigned char* p = reinterpret_cast<const unsigned char*>(str.data());
            const size_t n = str.size();
            size_t i = 0;
            while (i < n) {
                unsigned char c = p[i];
                uint32_t cp = 0;
                size_t extra = 0;
                if (c < 0x80) { cp = c; extra = 0; }
                else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
                else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
                else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
                else { ++i; continue; }          // 非法首字节，跳过
                if (i + extra >= n) break;       // 截断序列
                bool ok = true;
                for (size_t k = 1; k <= extra; ++k) {
                    if ((p[i + k] & 0xC0) != 0x80) { ok = false; break; }
                    cp = (cp << 6) | (p[i + k] & 0x3F);
                }
                if (!ok) { ++i; continue; }
                i += extra + 1;
                if (sizeof(wchar_t) == 2 && cp > 0xFFFF) {
                    cp -= 0x10000;
                    out.push_back(static_cast<wchar_t>(0xD800 + (cp >> 10)));
                    out.push_back(static_cast<wchar_t>(0xDC00 + (cp & 0x3FF)));
                }
                else {
                    out.push_back(static_cast<wchar_t>(cp));
                }
            }
            return out;
#endif
        }

        std::wstring to_wstring_auto(const std::string& str) {
            return (textEncoding() == TextEncoding::UTF8) ? to_wstring_utf8(str) : to_wstring_ansi(str);
        }

        // 按 '\n' 拆行，并去掉行尾的 '\r'
        std::vector<std::wstring> split_lines(const std::wstring& text) {
            std::vector<std::wstring> lines;
            size_t start = 0;
            size_t end = text.find(L'\n');

            while (end != std::wstring::npos) {
                std::wstring line = text.substr(start, end - start);
                if (!line.empty() && line.back() == L'\r') {
                    line.pop_back();
                }
                lines.push_back(line);
                start = end + 1;
                end = text.find(L'\n', start);
            }
            std::wstring lastLine = text.substr(start);
            if (!lastLine.empty() && lastLine.back() == L'\r') {
                lastLine.pop_back();
            }
            lines.push_back(lastLine);
            return lines;
        }

        int measure_w(const std::wstring& s, int fontSize, const std::wstring& fontName,
                      const FontStyle& style) {
            int w = 0, h = 0;
            measureText(s, fontSize, fontName, style, w, h);
            return w;
        }

        // 中文排版的禁则字符集
        //   行首禁止：，。、；：？！）〕］｝〉》」』】"'·…%‰℃ 等标点
        //   行尾禁止：（〔［｛〈《「『【"' 等开引号/开括号
        bool is_no_start(wchar_t ch) {
            static const wchar_t* kNoStart =
                L"，。、；：？！）〕］｝〉》」』】”’·…‰℃%";
            for (const wchar_t* p = kNoStart; *p; ++p) if (*p == ch) return true;
            switch (ch) {
            case L',': case L'.': case L';': case L':': case L'?': case L'!':
            case L')': case L']': case L'}': case L'"': case L'\'':
                return true;
            default:
                return false;
            }
        }

        bool is_no_end(wchar_t ch) {
            static const wchar_t* kNoEnd = L"（〔［｛〈《「『【“‘";
            for (const wchar_t* p = kNoEnd; *p; ++p) if (*p == ch) return true;
            switch (ch) {
            case L'(': case L'[': case L'{':
                return true;
            default:
                return false;
            }
        }

        // 把一行逻辑文本按宽度贪心断行。
        // 拉丁文优先在空格处断开，CJK 没有空格则逐字断开。
        std::vector<std::wstring> wrap_by_width(const std::wstring& logical, float maxWidth,
                                                int fontSize, const std::wstring& fontName,
                                                const FontStyle& style) {
            std::vector<std::wstring> out;
            if (logical.empty()) { out.push_back(L""); return out; }
            if (maxWidth <= 0) { out.push_back(logical); return out; }

            std::wstring cur;
            for (wchar_t ch : logical) {
                std::wstring cand = cur + ch;
                if (cur.empty() || (float)measure_w(cand, fontSize, fontName, style) <= maxWidth) {
                    cur = cand;
                    continue;
                }

                // 需要断行。禁则在断行这一刻处理，而不是事后修正 ——
                // 这样被带到下一行的字符还能继续参与后续填充。
                std::wstring carry;
                if (is_no_start(ch) && cur.size() > 1) {
                    // 下一个字是行首禁则（如 '，'）：把当前行末字一起带下去，
                    // 断点提前一个字，标点就不会落在行首。
                    carry = cur.back();
                    cur.pop_back();
                }
                while (cur.size() > 1 && is_no_end(cur.back())) {
                    // 断行后当前行以开括号/开引号结尾：也带下去
                    carry.insert(carry.begin(), cur.back());
                    cur.pop_back();
                }

                if (carry.empty()) {
                    // 拉丁文优先在最后一个空格处断开，避免劈开单词
                    size_t space = cur.find_last_of(L' ');
                    if (space != std::wstring::npos && space + 1 < cur.size()) {
                        std::wstring tail = cur.substr(space + 1);
                        out.push_back(cur.substr(0, space));
                        cur = tail + ch;
                        continue;
                    }
                }

                out.push_back(cur);
                cur = carry + ch;
            }
            if (!cur.empty()) out.push_back(cur);
            return out;
        }


        // 贪心断行会产生"标点在行首/开括号在行尾"的难看结果，这里做一次修正。
//
// 采用「追い出し」：把前一行末尾的字一起挪到下一行，而不是让标点挤在上一行
// 造成溢出。这样文字始终待在矩形内 —— 对以矩形为边界的排版更重要。
void apply_kinsoku(std::vector<std::wstring>& lines) {
            for (size_t i = 0; i + 1 < lines.size(); ++i) {
                // 下一行以禁则字符开头 → 把当前行最后一个字一起挪下去
                // （挪到前面后，禁则字符不再是行首）
                while (!lines[i + 1].empty() && is_no_start(lines[i + 1].front())
                       && lines[i].size() > 1) {
                    wchar_t moved = lines[i].back();
                    lines[i].pop_back();
                    lines[i + 1].insert(lines[i + 1].begin(), moved);
                }
                // 当前行以禁则字符结尾 → 把它推到下一行开头
                while (lines[i].size() > 1 && is_no_end(lines[i].back())) {
                    lines[i + 1].insert(lines[i + 1].begin(), lines[i].back());
                    lines[i].pop_back();
                }
            }
            // 修正后可能产生空行，去掉（但要至少保留一行）
            lines.erase(std::remove_if(lines.begin(), lines.end(),
                [](const std::wstring& s) { return s.empty(); }), lines.end());
            if (lines.empty()) lines.push_back(L"");
        }

        // 整段文本（含 '\n'）按宽度断行后的每一行
        // lineHeight 返回单行高度（取第一个可测量行的高度）
        std::vector<std::wstring> layout_lines(const std::wstring& text, float maxWidth,
                                               int fontSize, const std::wstring& fontName,
                                               const FontStyle& style, int* lineHeight) {
            std::vector<std::wstring> out;
            for (const auto& logical : split_lines(text)) {
                auto parts = wrap_by_width(logical, maxWidth, fontSize, fontName, style);
                // 禁则只在真正发生断行时才有意义（单行不需要调整）
                if (parts.size() > 1) apply_kinsoku(parts);
                for (auto& part : parts) {
                    out.push_back(part);
                }
            }

            int lh = 0;
            for (const auto& l : out) {
                if (l.empty()) continue;
                int w = 0, h = 0;
                if (measureText(l, fontSize, fontName, style, w, h)) { lh = h; break; }
            }
            if (lh == 0) {
                int w = 0, h = 0;
                if (measureText(L"Ag", fontSize, fontName, style, w, h)) lh = h;
            }
            if (lineHeight) *lineHeight = lh;
            return out;
        }

    } // namespace internal

    bool measureText(const std::wstring& text, int fontSize, const std::wstring& fontName,
        const FontStyle& style, int& width, int& height) {
        return text_backend::measure(text, fontSize, fontName, style, &width, &height);
    }

    bool measureText(const std::string& text, int fontSize, const std::string& fontName,
        const FontStyle& style, int& width, int& height) {
        return measureText(internal::to_wstring_auto(text), fontSize,
            internal::to_wstring_auto(fontName), style, width, height);
    }

    int calculateFontSize(const std::wstring& text, float maxWidth, float maxHeight,
        int preferredFontSize, const std::wstring& fontName, const FontStyle& style) {

        if (text.empty() || maxWidth <= 0 || maxHeight <= 0)
            return 1;

        // 判断某个字号换行后能否完整放进矩形
        auto fits = [&](int size) -> bool {
            int lh = 0;
            auto lines = internal::layout_lines(text, maxWidth, size, fontName, style, &lh);
            if (lh <= 0 || lines.empty()) return false;
            if ((float)lh * (float)lines.size() > maxHeight) return false;
            for (const auto& l : lines) {
                if (l.empty()) continue;
                int w = 0, h = 0;
                if (!measureText(l, size, fontName, style, w, h)) return false;
                if ((float)w > maxWidth) return false;
            }
            return true;
        };

        bool wantMaxFill = (preferredFontSize <= 0);

        if (!wantMaxFill && fits(preferredFontSize)) {
            return preferredFontSize;
        }

        int minSize = 1;
        int maxSize = std::min(static_cast<int>(maxWidth), static_cast<int>(maxHeight));
        int optimalSize = minSize;

        while (minSize <= maxSize) {
            int midSize = (minSize + maxSize) / 2;
            if (fits(midSize)) {
                optimalSize = midSize;
                minSize = midSize + 1;
            }
            else {
                maxSize = midSize - 1;
            }
        }

        return optimalSize;
    }

    int calculateFontSize(const std::string& text, float maxWidth, float maxHeight,
        int preferredFontSize, const std::string& fontName, const FontStyle& style) {
        return calculateFontSize(internal::to_wstring_auto(text), maxWidth, maxHeight,
            preferredFontSize, internal::to_wstring_auto(fontName), style);
    }

    bool text(Buffer& buffer, float x, float y, const std::wstring& text,
        int fontSize, const Color& textColor, const FontStyle& style, const std::wstring& fontName) {
        return text_backend::draw(buffer, text, x, y, x, y, textColor, fontSize, fontName, style);
    }

    bool text(Buffer& buffer, float x, float y, const std::string& text,
        int fontSize, const Color& textColor, const FontStyle& style, const std::string& fontName) {
        return pa2d::text(buffer, x, y, internal::to_wstring_auto(text),
            fontSize, textColor, style, internal::to_wstring_auto(fontName));
    }

    bool textInRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::wstring& text,
        int fontSize, const Color& color, const FontStyle& style, const std::wstring& fontName) {
        if (!buffer.isValid() || text.empty()) return false;

        // 按矩形宽度自动换行（'\n' 强制换行），字号不变
        int lineHeight = 0;
        std::vector<std::wstring> lines =
            internal::layout_lines(text, rectWidth, fontSize, fontName, style, &lineHeight);
        if (lineHeight <= 0 || lines.empty()) return false;

        const float totalHeight = (float)lineHeight * (float)lines.size();
        const float centerX = rectX + rectWidth / 2.0f;
        const float centerY = rectY + rectHeight / 2.0f;
        float y = centerY - totalHeight / 2.0f;

        for (const auto& line : lines) {
            if (!line.empty()) {
                int w = 0, h = 0;
                if (measureText(line, fontSize, fontName, style, w, h)) {
                    text_backend::draw(buffer, line, centerX - (float)w / 2.0f, y, centerX, centerY,
                        color, fontSize, fontName, style);
                }
            }
            y += (float)lineHeight;
        }
        return true;
    }

    bool textInRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::string& text,
        int fontSize, const Color& color, const FontStyle& style, const std::string& fontName) {
        return textInRect(buffer, rectX, rectY, rectWidth, rectHeight, internal::to_wstring_auto(text),
            fontSize, color, style, internal::to_wstring_auto(fontName));
    }

    bool textFitRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::wstring& text,
        int preferredFontSize, const Color& color, const FontStyle& style, const std::wstring& fontName) {
        if (!buffer.isValid() || text.empty()) return false;

        int optimalSize = calculateFontSize(text, rectWidth, rectHeight,
            preferredFontSize, fontName, style);

        return textInRect(buffer, rectX, rectY, rectWidth, rectHeight, text,
            optimalSize, color, style, fontName);
    }

    bool textFitRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::string& text,
        int preferredFontSize, const Color& color, const FontStyle& style, const std::string& fontName) {
        return textFitRect(buffer, rectX, rectY, rectWidth, rectHeight, internal::to_wstring_auto(text),
            preferredFontSize, color, style, internal::to_wstring_auto(fontName));
    }

    bool textCentered(Buffer& buffer, float centerX, float centerY, const std::wstring& text,
        int fontSize, const Color& color, const FontStyle& style, const std::wstring& fontName) {

        if (!buffer.isValid() || text.empty()) return false;

        std::vector<std::wstring> lines = internal::split_lines(text);

        int singleLineHeight = 0;
        std::vector<int> lineWidths;

        for (const auto& line : lines) {
            int w = 0, h = 0;
            if (measureText(line, fontSize, fontName, style, w, h)) {
                lineWidths.push_back(w);
                if (singleLineHeight == 0) singleLineHeight = h;
            }
            else {
                lineWidths.push_back(0);
            }
        }

        int totalHeight = singleLineHeight * (int)lines.size();
        if (totalHeight == 0) return false;

        float currentY = centerY - (float)totalHeight / 2.0f;

        for (size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].empty()) {
                currentY += singleLineHeight;
                continue;
            }
            float x = centerX - (float)lineWidths[i] / 2.0f;
            text_backend::draw(buffer, lines[i], x, currentY, centerX, centerY,
                color, fontSize, fontName, style);
            currentY += singleLineHeight;
        }
        return true;
    }

    bool textCentered(Buffer& buffer, float centerX, float centerY, const std::string& text,
        int fontSize, const Color& color, const FontStyle& style, const std::string& fontName) {
        return textCentered(buffer, centerX, centerY, internal::to_wstring_auto(text),
            fontSize, color, style, internal::to_wstring_auto(fontName));
    }

} // namespace pa2d
