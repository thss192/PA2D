// [dsh] 渲染冒烟测试：不需要窗口，各平台都能跑。
//
// 它画一批图形与文字，然后统计非背景像素，用最低限度但可断言的指标
// 确认「渲染链路真的产出了内容」——而不是只看能不能编译。
//
// 退出码：0 通过；2 某个场景几乎全空（渲染失效）；1 环境问题。
#include <pa2d.h>
#include <cstdio>
#include <cstdint>

using namespace pa2d;

namespace {

    const Color kBg = Color(0xFFFFFFFF);

    long countNonBackground(const Canvas& c) {
        const Buffer& b = c.getBuffer();
        long n = 0;
        const long total = (long)b.width * b.height;
        for (long i = 0; i < total; ++i) {
            const Color p = b.color[i];
            if (p.r != kBg.r || p.g != kBg.g || p.b != kBg.b) ++n;
        }
        return n;
    }

    int g_failed = 0;

    void check(const char* name, const Canvas& c, long minPixels) {
        const long n = countNonBackground(c);
        const bool ok = n >= minPixels;
        std::printf("  %-16s nonBg=%-7ld 需要>=%-6ld %s\n",
                    name, n, minPixels, ok ? "OK" : "FAIL");
        if (!ok) ++g_failed;
    }
}

int main() {
    std::printf("版本: %s\n", getVersion());
    std::printf("文字编码: %d (UTF8=%d)\n", (int)getTextEncoding(), (int)TextEncoding::UTF8);

    const int W = 400, H = 260;

    // 1) 基本图形
    {
        Canvas c(W, H, kBg);
        c.rect(20, 20, 160, 100, 0xFF3B82F6_fill)
            .circle(300, 70, 50, 0xFFEF4444_fill)
            .triangle(60, 240, 180, 240, 120, 150, 0xFF22C55E_fill);
        check("shapes", c, 5000);
    }

    // 2) 单行文字（ASCII）
    {
        Canvas c(W, H, kBg);
        c.text(20, 40, "Hello PA2D", 32, 0xFF111111);
        check("text_ascii", c, 300);
    }

    // 3) 多行居中
    {
        Canvas c(W, H, kBg);
        c.textCentered(W / 2, H / 2, "Line one\nLine two\nLine three", 22, 0xFF111111);
        check("text_centered", c, 300);
    }

    // 4) 矩形内自动换行
    {
        Canvas c(W, H, kBg);
        c.textInRect(20, 20, 180, 220,
                     "The quick brown fox jumps over the lazy dog", 18, 0xFF111111);
        check("text_in_rect", c, 300);
    }

    // 5) 自适应字号
    {
        Canvas c(W, H, kBg);
        // preferredFontSize=12 已能放下，所以按 12px 绘制，像素数不高是正常的
        c.textFitRect(20, 20, 360, 220, "FIT ME", 12, 0xFF111111);
        check("text_fit_rect", c, 100);
    }

    // 6) Alpha 混合：alpha=0 不应绘制
    {
        Canvas c(W, H, kBg);
        c.rect(10, 10, 100, 100, 0x00FF0000_fill);
        // alpha = 0 的语义是「不绘制」，所以这里期望恰好 0 个像素被修改
        const long n = countNonBackground(c);
        const bool ok = (n == 0);
        std::printf("  %-16s nonBg=%-7ld 需要==0      %s\n",
                    "alpha_zero", n, ok ? "OK" : "FAIL");
        if (!ok) ++g_failed;
    }

    std::printf("%s\n", g_failed == 0 ? "全部通过" : "存在失败项");
    return g_failed == 0 ? 0 : 2;
}