// ============================================================================
// ellipse 诊断台
//
// 已知症状：ellipse(cx,cy,w,h) 与 ellipse(cx,cy,w,h,0) 画出来大小不同。
//
// 判定方法：从中心沿 +x / +y 向外扫描，记录
//   "50% 覆盖半宽" —— 覆盖率跌到 0.5 的位置（这就是人眼看到的边缘）
//   "任何覆盖半宽" —— 最后一个非背景像素（含最淡的抗锯齿）
// 正确实现下，50% 覆盖半宽应当等于 w/2 或 h/2。
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  ellipse_probe.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>

using namespace pa2d;

namespace {

    const int   W = 1120, H = 900;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color OKC = Color(0xFF059669);
    const Color FILL = Color(0xFF000000);

    struct Ext {
        float half50x = 0, half50y = 0;     // 50% 覆盖
        float halfAnyX = 0, halfAnyY = 0;   // 任何覆盖
    };

    // 黑画在白上：覆盖率 = (255 - r) / 255
    Ext measure(const Canvas& c, int cx, int cy) {
        const Buffer& b = c.getBuffer();
        auto cov = [&](int x, int y) { return (255 - b.color[(size_t)y * b.width + x].r) / 255.0f; };

        Ext e;
        for (int d = 1; d < b.width; ++d) {
            const int x = cx + d;
            if (x >= b.width) break;
            const float v = cov(x, cy);
            if (v > 0.0f) e.halfAnyX = (float)d;
            if (v >= 0.5f) e.half50x = (float)d;
            if (v <= 0.0f && e.halfAnyX > 0) break;
        }
        for (int d = 1; d < b.height; ++d) {
            const int y = cy + d;
            if (y >= b.height) break;
            const float v = cov(cx, y);
            if (v > 0.0f) e.halfAnyY = (float)d;
            if (v >= 0.5f) e.half50y = (float)d;
            if (v <= 0.0f && e.halfAnyY > 0) break;
        }
        return e;
    }

    void card(Canvas& b, int x, int y, int w, int h, const char* title, const char* note) {
        b.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        b.text(x + 12, y + 10, title, 13, INK);
        if (note) b.text(x + 12, y + 30, note, 12, DIM);
    }

    // 画一个椭圆并对比期望的半宽/半高
    void runCase(Canvas& board, int x, int y, int w, int h,
                 const char* title, const char* note,
                 float expectHalfW, float expectHalfH,
                 void (*draw)(Canvas&, float, float)) {
        card(board, x, y, w, h, title, note);

        const int size = 124;
        const float cx = size * 0.5f, cy = size * 0.5f;
        Canvas cell(size, size, 0xFFFFFFFF);
        draw(cell, cx, cy);
        board.blit(cell, x + (w - size) / 2, y + 46);

        const Ext e = measure(cell, (int)cx, (int)cy);
        const float dx = std::abs(e.half50x - expectHalfW);
        const float dy = std::abs(e.half50y - expectHalfH);

        char l1[160], l2[160];
        std::snprintf(l1, sizeof(l1), "半宽 50%%=%.1f 应 %.1f %s", e.half50x, expectHalfW,
                      (dx > 0.6f) ? "✗" : "✓");
        std::snprintf(l2, sizeof(l2), "半高 50%%=%.1f 应 %.1f %s", e.half50y, expectHalfH,
                      (dy > 0.6f) ? "✗" : "✓");
        board.text(x + 12, y + h - 44, l1, 12, (dx > 0.6f) ? BAD : OKC);
        board.text(x + 12, y + h - 24, l2, 12, (dy > 0.6f) ? BAD : OKC);
    }

} // namespace

// ---- 各种画法 ----
static void eCircle(Canvas& c, float cx, float cy) {
    c.circle(cx, cy, 46.0f, Style().fill(FILL));           // 参照：圆
}
static void eRect(Canvas& c, float cx, float cy) {
    c.rect(cx - 46, cy - 46, 92, 92, Style().fill(FILL));  // 参照：矩形
}
static void eEll4(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 92.0f, 92.0f, Style().fill(FILL));   // 4 参数（无旋转）
}
static void eEll5(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 92.0f, 92.0f, 0.0f, Style().fill(FILL)); // 5 参数，角度 0
}
static void eEll4Wide(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 110.0f, 50.0f, Style().fill(FILL));
}
static void eEll5Wide(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 110.0f, 50.0f, 0.0f, Style().fill(FILL));
}
static void eEll4Tall(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 50.0f, 110.0f, Style().fill(FILL));
}
static void eEll5Tall(Canvas& c, float cx, float cy) {
    c.ellipse(cx, cy, 50.0f, 110.0f, 0.0f, Style().fill(FILL));
}

int main() {
    Canvas board(W, H, BG);

    board.text(24, 18, "ellipse 诊断台", 22, INK, FontStyle::Bold);
    board.text(24, 48, "「半宽 50%」= 从中心沿 x 向外，覆盖率跌到一半的位置 —— 这就是眼睛看到的边缘", 14, DIM);

    const int cw = 262, ch = 262, x0 = 26, y0 = 84;

    // 第 1 行
    runCase(board, x0,                 y0, cw, ch, "circle r=46（参照）", "直径 92", 46.0f, 46.0f, eCircle);
    runCase(board, x0 + (cw + 14),     y0, cw, ch, "rect 92x92（参照）",  "",        46.0f, 46.0f, eRect);
    runCase(board, x0 + 2 * (cw + 14), y0, cw, ch, "ellipse(92,92)",      "4 参数，无旋转", 46.0f, 46.0f, eEll4);
    runCase(board, x0 + 3 * (cw + 14), y0, cw, ch, "ellipse(92,92,0°)",   "5 参数，角度 0", 46.0f, 46.0f, eEll5);

    // 第 2 行
    const int y1 = y0 + ch + 14;
    runCase(board, x0,                 y1, cw, ch, "ellipse(110,50)",     "4 参数，扁的",   55.0f, 25.0f, eEll4Wide);
    runCase(board, x0 + (cw + 14),     y1, cw, ch, "ellipse(110,50,0°)",  "5 参数，扁的",   55.0f, 25.0f, eEll5Wide);
    runCase(board, x0 + 2 * (cw + 14), y1, cw, ch, "ellipse(50,110)",     "4 参数，高的",   25.0f, 55.0f, eEll4Tall);
    runCase(board, x0 + 3 * (cw + 14), y1, cw, ch, "ellipse(50,110,0°)",  "5 参数，高的",   25.0f, 55.0f, eEll5Tall);

    // 结论区
    {
        const int y = y1 + ch + 14, x = x0, w = W - 2 * x0, h = 120;
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 14, y + 12, "说明", 14, INK, FontStyle::Bold);
        board.text(x + 14, y + 40, "circle / rect 的 50% 覆盖线落在半径 - 0.5 处（过渡带位于形状内侧 1 像素）。", 12, DIM);
        board.text(x + 14, y + 62, "若 ellipse 的 50% 覆盖半宽比 46 大 1 以上，说明它的过渡带跑到形状外侧了。", 12, DIM);
        board.text(x + 14, y + 88, "两个重载若数值不同，说明它们走了不同的绘制路径。", 12, BAD);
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

    Loop loop(W, H, "PA2D ellipse 诊断台");
    while (loop.next()) loop.present(board);
    return 0;
}