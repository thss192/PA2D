// ============================================================================
// polyline 诊断台
//
// 已知症状：同样 width，polyline 比 line 粗，且边缘发灰。
// 这里把直线段、转角、端点、闭合四种情形都画出来，并统计：
//   - 非背景像素数（和理论值比，看整体偏粗多少）
//   - 每列的着色像素数（直线段应恒等于线宽）
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  polyline_probe.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>

using namespace pa2d;

namespace {

    const int   W = 1120, H = 1000;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color OKC = Color(0xFF059669);
    const Color STROKE = Color(0xFF111827);

    struct Stats {
        long total = 0;      // 着色像素数
        int  thickMin = 0;   // 每列着色的最小/最大/平均
        int  thickMax = 0;
        double thickAvg = 0;
    };

    // 统计非白像素，并给出"每列有多少个着色像素"的分布
    Stats measure(const Canvas& c) {
        const Buffer& b = c.getBuffer();
        Stats s;
        std::vector<int> perCol(b.width, 0);
        for (int y = 0; y < b.height; ++y) {
            for (int x = 0; x < b.width; ++x) {
                const Color p = b.color[(size_t)y * b.width + x];
                if (p.r != 255 || p.g != 255 || p.b != 255) {
                    ++s.total;
                    ++perCol[x];
                }
            }
        }
        int mn = 1 << 30, mx = 0, sum = 0, n = 0;
        for (int v : perCol) {
            if (v > 0) { mn = std::min(mn, v); mx = std::max(mx, v); sum += v; ++n; }
        }
        s.thickMin = (n ? mn : 0);
        s.thickMax = mx;
        s.thickAvg = n ? (double)sum / n : 0.0;
        return s;
    }

    void card(Canvas& b, int x, int y, int w, int h, const char* title, const char* note) {
        b.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        b.text(x + 12, y + 10, title, 13, INK);
        if (note) b.text(x + 12, y + 30, note, 12, DIM);
    }

    // 画一个用例并标注统计结果
    void runCase(Canvas& board, int x, int y, int w, int h,
                 const char* title, const char* note,
                 int expectThick,
                 void (*draw)(Canvas&, int, int)) {
        card(board, x, y, w, h, title, note);

        const int size = 130;
        Canvas cell(size, size, 0xFFFFFFFF);
        draw(cell, size, 0);
        board.blit(cell, x + (w - size) / 2, y + 46);

        const Stats s = measure(cell);
        char line[160];
        if (expectThick > 0) {
            std::snprintf(line, sizeof(line), "像素 %ld  每列粗细 min%d/max%d/avg%.1f（应 %d）",
                          s.total, s.thickMin, s.thickMax, s.thickAvg, expectThick);
            const bool bad = (s.thickMax > expectThick) || (s.thickAvg > expectThick + 0.4);
            board.text(x + 12, y + h - 22, line, 11, bad ? BAD : OKC);
        } else {
            std::snprintf(line, sizeof(line), "像素 %ld  每列 min%d/max%d/avg%.1f",
                          s.total, s.thickMin, s.thickMax, s.thickAvg);
            board.text(x + 12, y + h - 22, line, 11, DIM);
        }
    }

} // namespace

// ---------------- 用例 ----------------

// 水平直线：line
static void dLine2(Canvas& c, int s, int) {
    c.line(s * 0.1f, s * 0.5f, s * 0.9f, s * 0.5f, Style().stroke(STROKE).width(2));
}
// 水平直线：polyline 两点
static void dPoly2(Canvas& c, int s, int) {
    c.polyline({ {s * 0.1f, s * 0.5f}, {s * 0.9f, s * 0.5f} }, Style().stroke(STROKE).width(2));
}
// 水平直线 width=6
static void dLine6(Canvas& c, int s, int) {
    c.line(s * 0.1f, s * 0.5f, s * 0.9f, s * 0.5f, Style().stroke(STROKE).width(6));
}
static void dPoly6(Canvas& c, int s, int) {
    c.polyline({ {s * 0.1f, s * 0.5f}, {s * 0.9f, s * 0.5f} }, Style().stroke(STROKE).width(6));
}
// 直角转角：polyline vs 两条 line
static void dPolyCorner(Canvas& c, int s, int) {
    c.polyline({ {s * 0.15f, s * 0.3f}, {s * 0.5f, s * 0.7f}, {s * 0.85f, s * 0.3f} },
        Style().stroke(STROKE).width(6));
}
static void dLinesCorner(Canvas& c, int s, int) {
    c.line(s * 0.15f, s * 0.3f, s * 0.5f, s * 0.7f, Style().stroke(STROKE).width(6));
    c.line(s * 0.5f, s * 0.7f, s * 0.85f, s * 0.3f, Style().stroke(STROKE).width(6));
}
// 闭合三角形
static void dPolyClosed(Canvas& c, int s, int) {
    c.polyline({ {s * 0.5f, s * 0.15f}, {s * 0.85f, s * 0.8f}, {s * 0.15f, s * 0.8f} },
        Style().stroke(STROKE).width(6), true);
}
// 单点 / 重复点
static void dPolyOnePoint(Canvas& c, int s, int) {
    c.polyline({ {s * 0.5f, s * 0.5f} }, Style().stroke(STROKE).width(6));
}
static void dPolyDup(Canvas& c, int s, int) {
    c.polyline({ {s * 0.2f, s * 0.5f}, {s * 0.2f, s * 0.5f}, {s * 0.8f, s * 0.5f} },
        Style().stroke(STROKE).width(6));
}

int main() {
    Canvas board(W, H, BG);

    board.text(24, 18, "polyline 诊断台", 22, INK, FontStyle::Bold);
    board.text(24, 48, "「每列粗细」是沿 x 逐列统计着色像素数；水平直线段应恒等于线宽", 14, DIM);

    const int cw = 262, ch = 250, x0 = 26, y0 = 84;

    // 第 1 行：直线粗细对比
    runCase(board, x0,                 y0, cw, ch, "line  w=2",      "参照", 2, dLine2);
    runCase(board, x0 + (cw + 14),     y0, cw, ch, "polyline  w=2",  "两点折线，应与 line 相同", 2, dPoly2);
    runCase(board, x0 + 2 * (cw + 14), y0, cw, ch, "line  w=6",      "参照", 6, dLine6);
    runCase(board, x0 + 3 * (cw + 14), y0, cw, ch, "polyline  w=6",  "两点折线", 6, dPoly6);

    // 第 2 行：转角与端点
    const int y1 = y0 + ch + 14;
    runCase(board, x0,                 y1, cw, ch, "polyline 转角",      "三点的折角，看接头是否缺口或鼓包", 0, dPolyCorner);
    runCase(board, x0 + (cw + 14),     y1, cw, ch, "两条 line 拼转角",  "参照：应该与上面一致",           0, dLinesCorner);
    runCase(board, x0 + 2 * (cw + 14), y1, cw, ch, "polyline 闭合",      "closed = true",                  0, dPolyClosed);
    runCase(board, x0 + 3 * (cw + 14), y1, cw, ch, "polyline 单点",      "只有一个点，应什么都不画",       0, dPolyOnePoint);

    // 第 3 行：放大对比 + 重复点
    {
        const int y = y1 + ch + 14, h = 210;
        const int x = x0, w = 2 * cw + 14;
        card(board, x, y, w, h, "放大 5 倍：line vs polyline 的横截面", "左 line 应正好 2 行，右 polyline 若多出行即为偏粗");

        Canvas za(36, 20, 0xFFFFFFFF);
        za.line(0, 10, 36, 10, Style().stroke(STROKE).width(2));
        board.drawScaled(za, x + 150.0f, y + 120.0f, 5.0f);

        Canvas zb(36, 20, 0xFFFFFFFF);
        zb.polyline({ {0.0f, 10.0f}, {36.0f, 10.0f} }, Style().stroke(STROKE).width(2));
        board.drawScaled(zb, x + 380.0f, y + 120.0f, 5.0f);

        board.text(x + 20, y + 190, "左：line（2 行）        右：polyline（?? 行）", 12, DIM);
    }
    {
        const int y = y1 + ch + 14, h = 210;
        const int x = x0 + 2 * (cw + 14), w = 2 * cw + 14;
        card(board, x, y, w, h, "polyline 重复点", "相邻两点相同，不应影响结果");

        Canvas zc(130, 130, 0xFFFFFFFF);
        dPolyDup(zc, 130, 0);
        board.blit(zc, x + 20, y + 46);
        const Stats s = measure(zc);
        char line[160];
        std::snprintf(line, sizeof(line), "像素 %ld  每列 min%d/max%d/avg%.1f", s.total, s.thickMin, s.thickMax, s.thickAvg);
        board.text(x + 20, y + 186, line, 12, DIM);

        const Stats ref = [] { Canvas t(130, 130, 0xFFFFFFFF);
                               t.polyline({ {26.0f, 65.0f}, {104.0f, 65.0f} }, Style().stroke(STROKE).width(6));
                               return measure(t); }();
        std::snprintf(line, sizeof(line), "对照（无重复点）像素 %ld  每列 avg%.1f", ref.total, ref.thickAvg);
        board.text(x + 20, y + 164, line, 12, (std::abs(s.thickAvg - ref.thickAvg) > 0.5) ? BAD : OKC);
    }

    if (const char* out = std::getenv("PA2D_SNAPSHOT")) {
        const Buffer& b = board.getBuffer();
        FILE* f = std::fopen(out, "wb");
        if (!f) { std::printf("写出失败: %s\n", out); return 1; }
        std::fprintf(f, "P6\n%d %d\n255\n", b.width, b.height);
        for (int y = 0; y < b.height; ++y) {
            for (int x = 0; x < b.width; ++x) {
                const Color p = b.color[(size_t)y * b.width + x];
                std::fputc(p.r, f); std::fputc(p.g, f); std::fputc(p.b, f);
            }
        }
        std::fclose(f);
        std::printf("已写出: %s\n", out);
        return 0;
    }

    Loop loop(W, H, "PA2D polyline 诊断台");
    while (loop.next()) loop.present(board);
    return 0;
}