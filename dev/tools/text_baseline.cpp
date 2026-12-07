// 文字渲染基准：把一批文字场景渲染出来，输出每个场景的像素哈希。
//
// 用途：重构 draw_text（拆分「跨平台排版 + 平台光栅」）前后各跑一次，
// 输出必须逐字节相同 —— 否则说明重构改变了渲染行为。
//
// 构建后直接运行，把 stdout 重定向到文件保存即可。

// 只包含编译侧头文件：pa2d.h 与 canvas.h/draw_text.h 对 Buffer/Color 等
// 各有一份定义，混在同一个 TU 里会重定义冲突。
#include "canvas.h"
#include "draw_text.h"
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>

using namespace pa2d;

// FNV-1a 64
static uint64_t hashBuffer(const Buffer& b) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(b.color);
    size_t n = (size_t)b.width * (size_t)b.height * 4;
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static void report(const char* name, const Canvas& c) {
    const Buffer& b = c.getBuffer();
    std::printf("%-34s %dx%d  %016llX\n", name, b.width, b.height,
                (unsigned long long)hashBuffer(b));
}

int main() {
    // 基准里用的是 std::string 的 UTF-8 中文字面量，必须显式声明编码，
    // 否则桌面端会按 ANSI/GBK 解码，中文用例测到的是乱码。
    setTextEncoding(TextEncoding::UTF8);

    std::printf("== 文字渲染基准 ==\n");
    std::printf("编码: %d (UTF8=%d)\n", (int)getTextEncoding(), (int)TextEncoding::UTF8);

    const int W = 640, H = 480;

    // ---- 1) 单行 text：ASCII / 中文 / 不同字号 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Hello PA2D", 16, Color(0xFF000000));
        report("text_ascii_16", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Hello PA2D", 32, Color(0xFF000000));
        report("text_ascii_32", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "你好，世界！", 24, Color(0xFF000000));
        report("text_cjk_24", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "The quick brown fox jumps over the lazy dog", 18, Color(0xFF000000));
        report("text_long_18", c);
    }

    // ---- 2) 字体样式 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Bold text 粗体", 24, Color(0xFF000000), FontStyle::Bold);
        report("text_bold", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Italic text 斜体", 24, Color(0xFF000000), FontStyle::Italic);
        report("text_italic", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Underline 下划线", 24, Color(0xFF000000), FontStyle::Underline);
        report("text_underline", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "Strikeout 删除线", 24, Color(0xFF000000), FontStyle::Strikeout);
        report("text_strikeout", c);
    }

    // ---- 3) 旋转 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(200, 200, "Rotated 旋转", 28, Color(0xFF000000), FontStyle().rotation(30.0f));
        report("text_rot30", c);
    }

    // ---- 4) 居中 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textCentered(W / 2, H / 2, "Centered 居中", 28, Color(0xFF000000));
        report("text_centered_1line", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textCentered(W / 2, H / 2, "第一行\n第二行 line two\n第三行", 22, Color(0xFF000000));
        report("text_centered_3line", c);
    }

    // ---- 5) 矩形内 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textInRect(40, 40, 400, 200, "第一行\nSecond line\n第三行，稍长一点点", 20, Color(0xFF000000));
        report("text_in_rect", c);
    }

    // ---- 5b) 强制换行：长文本放进窄矩形 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textInRect(20, 20, 180, 300,
            "The quick brown fox jumps over the lazy dog and keeps running far away",
            18, Color(0xFF000000));
        report("text_in_rect_wrap_latin", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textInRect(20, 20, 160, 300,
            "\u8fd9\u662f\u4e00\u6bb5\u4e2d\u6587\u6587\u672c\uff0c\u7528\u6765\u9a8c\u8bc1\u6362\u884c\u662f\u5426\u6b63\u786e\u3002\u4e2d\u6587\u6ca1\u6709\u7a7a\u683c\uff0c\u5e94\u8be5\u9010\u5b57\u65ad\u884c\u3002",
            18, Color(0xFF000000));
        report("text_in_rect_wrap_cjk", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textFitRect(20, 20, 160, 90,
            "Fit this long sentence into a small box", 12, Color(0xFF000000));
        report("text_fit_rect_wrap", c);
    }
    // ---- 6) 自适应字号 ----
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textFitRect(20, 20, 600, 120, "Fit Rect 自适应", 12, Color(0xFF000000));
        report("text_fit_rect", c);
    }
    {
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.textFitRect(20, 20, 200, 60, "Tight fit", 12, Color(0xFF000000));
        report("text_fit_rect_tight", c);
    }

    // ---- 7) 测量与字号计算（纯数值，不涉及像素）----
    std::printf("-- measure --\n");
    {
        // 只打印索引与数值：%ls 在控制台会受代码页影响，基准文件必须与区域设置无关
        const wchar_t* samples[] = { L"Hello", L"\u4f60\u597d\u4e16\u754c", L"The quick brown fox", L"" };
        for (int i = 0; i < 4; ++i) {
            int w = 0, h = 0;
            bool ok = measureText(std::wstring(samples[i]), 24, L"Microsoft YaHei", FontStyle::Regular, w, h);
            std::printf("measure 24  [%d] ok=%d w=%d h=%d\n", i, (int)ok, w, h);
        }
    }
    {
        for (int sz : { 12, 24, 48 }) {
            int w = 0, h = 0;
            measureText(std::wstring(L"Hello"), sz, L"Microsoft YaHei", FontStyle::Regular, w, h);
            std::printf("measure sz=%d w=%d h=%d\n", sz, w, h);
        }
    }
    std::printf("-- calculateFontSize --\n");
    {
        int s1 = calculateFontSize(std::wstring(L"Hello world"), 300, 100, 12, L"Microsoft YaHei", FontStyle::Regular);
        int s2 = calculateFontSize(std::wstring(L"Hello world"), 100, 30, 12, L"Microsoft YaHei", FontStyle::Regular);
        std::printf("calc(300x100)=%d  calc(100x30)=%d\n", s1, s2);
    }

    // ---- 8) 抗锯齿开关 ----
    {
        setTextAntialias(false);
        Canvas c(W, H);
        c.clear(Color(0xFFFFFFFF));
        c.text(10, 10, "No antialias", 28, Color(0xFF000000));
        report("text_no_antialias", c);
        setTextAntialias(true);
    }

    std::printf("== 结束 ==\n");
    return 0;
}