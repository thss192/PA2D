// ============================================================================
// PA2D 渲染一致性看板（验收用）
//
// 这四块对应之前修过的四个问题，现在应该全部显示「一致」：
//
//   ① 圆 / 椭圆 / 扇形 / 矩形 —— 同一半径时尺寸应完全一致
//   ② triangle 填充 —— 边缘应有灰度过渡，不能只有黑白两级
//   ③ polyline 与 line —— 同样 width 时粗细必须相同
//   ④ rect 尺寸 —— 声明多少就该画多少
//
// 每块下方是即时测量值，跑起来就知道有没有回归。
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  tests.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <set>
#include <algorithm>

using namespace pa2d;

namespace {

    const int   W = 1100, H = 960;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color GOOD = Color(0xFF059669);
    const Color BAD = Color(0xFFDC2626);
    const Color FILL = Color(0xFF000000);     // 纯黑便于测量

    void card(Canvas& b, int x, int y, int w, int h, const char* title, const char* sub) {
        b.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        b.text(x + 16, y + 14, title, 18, INK, FontStyle::Bold);
        if (sub) b.text(x + 16, y + 42, sub, 13, DIM);
    }

    // 覆盖率（纯黑填充，满覆盖 = 255）
    inline float coverage(const Buffer& b, int x, int y) {
        return (255 - b.color[(size_t)y * b.width + x].r) / 255.0f;
    }

    // 从中心沿 +x 找覆盖率跨过 50% 的位置，相邻像素线性插值
    float half50(const Canvas& c, int cx, int cy) {
        const Buffer& b = c.getBuffer();
        float prevD = -1.0f, prevC = 1.0f;
        for (int d = 1; d < b.width; ++d) {
            const int px = cx + d;
            if (px >= b.width) break;
            const float cov = coverage(b, px, cy);
            if (cov < 0.5f) {
                if (prevD < 0.0f) return (float)d + 0.5f;
                const float t = (prevC - 0.5f) / (prevC - cov);
                return prevD + t * ((float)d - prevD) + 0.5f;
            }
            prevD = (float)d; prevC = cov;
        }
        return prevD + 0.5f;
    }

    // 沿 +x 方向的完整覆盖跨度（第一个到最后一个非零覆盖率像素）
    int spanX(const Canvas& c, int cy) {
        const Buffer& b = c.getBuffer();
        int first = -1, last = -1;
        for (int x = 0; x < b.width; ++x) {
            if (coverage(b, x, cy) > 0.0f) { if (first < 0) first = x; last = x; }
        }
        return last - first + 1;
    }

    // 灰度级数（判断有没有抗锯齿）
    int grayLevels(const Canvas& c) {
        const Buffer& b = c.getBuffer();
        std::set<int> s;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) s.insert(b.color[i].r);
        return (int)s.size();
    }

} // namespace

int main() {
    Canvas board(W, H, BG);

    board.text(24, 18, "PA2D 渲染一致性看板", 22, INK, FontStyle::Bold);
    board.text(24, 48, "四个曾经出过问题的点，现在应该全部一致；下方是即时测量值", 14, DIM);

    const float R = 24.0f;      // 统一半径
    const int   S = 64;         // 小图尺寸
    const int   C = S / 2;      // 中心

    // ================= ① 四种图元同半径 =================
    {
        const int X = 20, Y = 80, CW = 250, CH = 400;
        card(board, X, Y, CW, CH, "① 四种图元半径一致", "同一个半径，画出来应该一样大");

        struct Case { const char* name; };
        Canvas a(S, S, 0xFFFFFFFF); a.circle(C, C, R, Style().fill(FILL));
        Canvas b(S, S, 0xFFFFFFFF); b.ellipse(C, C, R * 2, R * 2, Style().fill(FILL));
        Canvas c(S, S, 0xFFFFFFFF); c.sector(C, C, R, 0.f, 360.f, Style().fill(FILL));
        Canvas d(S, S, 0xFFFFFFFF); d.rect(C - R, C - R, R * 2, R * 2, Style().fill(FILL));

        const float ha = half50(a, C, C), hb = half50(b, C, C),
                    hc = half50(c, C, C), hd = half50(d, C, C);

        board.drawScaled(a, X + 65.0f,  Y + 130.0f, 1.6f);
        board.drawScaled(b, X + 185.0f, Y + 130.0f, 1.6f);
        board.drawScaled(c, X + 65.0f,  Y + 260.0f, 1.6f);
        board.drawScaled(d, X + 185.0f, Y + 260.0f, 1.6f);

        board.text(X + 40,  Y + 200, "circle", 12, DIM);
        board.text(X + 155, Y + 200, "ellipse", 12, DIM);
        board.text(X + 40,  Y + 330, "sector", 12, DIM);
        board.text(X + 155, Y + 330, "rect", 12, DIM);

        const float mx = std::max({ ha, hb, hc, hd });
        const float mn = std::min({ ha, hb, hc, hd });
        const bool ok = (mx - mn) < 0.6f;

        char line[160];
        std::snprintf(line, sizeof(line), "circle %.2f  ellipse %.2f  sector %.2f  rect %.2f", ha, hb, hc, hd);
        board.text(X + 16, Y + CH - 42, line, 12, ok ? GOOD : BAD);
        board.text(X + 16, Y + CH - 22, ok ? "四者一致" : "存在偏差", 13, ok ? GOOD : BAD);
    }

    // ================= ② triangle 抗锯齿 =================
    {
        const int X = 274, Y = 80, CW = 250, CH = 400;
        card(board, X, Y, CW, CH, "② triangle 抗锯齿", "边缘应有灰度过渡");

        Canvas tri(S, S, 0xFFFFFFFF);
        tri.triangle(6, 50, 58, 50, 32, 12, Style().fill(FILL));
        const int lvTri = grayLevels(tri);

        Canvas cir(S, S, 0xFFFFFFFF);
        cir.circle(C, C, R, Style().fill(FILL));
        const int lvCir = grayLevels(cir);

        board.drawScaled(tri, X + 125.0f, Y + 150.0f, 1.8f);
        board.drawScaled(cir, X + 125.0f, Y + 288.0f, 1.3f);
        board.text(X + 90, Y + 230, "triangle", 12, DIM);
        board.text(X + 82, Y + 342, "circle（参照）", 12, DIM);

        const bool ok = lvTri >= 3;
        char line[128];
        std::snprintf(line, sizeof(line), "灰度级：triangle %d / circle %d", lvTri, lvCir);
        board.text(X + 16, Y + CH - 22, line, 12, ok ? GOOD : BAD);
    }

    // ================= ③ line 与 polyline 同宽 =================
    {
        const int X = 528, Y = 80, CW = 250, CH = 400;
        card(board, X, Y, CW, CH, "③ line 与 polyline 同宽", "同样 width 粗细必须相同");

        // 竖直线：统计某一列上有多少像素被着色，即为线宽
        auto rowThickness = [](const Canvas& c, int col) -> int {
            const Buffer& b = c.getBuffer();
            int n = 0;
            for (int y = 0; y < b.height; ++y) if (coverage(b, col, y) > 0.f) ++n;
            return n;
        };

        Canvas l2(80, 40, 0xFFFFFFFF); l2.line(4, 20, 76, 20, Style().stroke(FILL).width(2));
        Canvas p2(80, 40, 0xFFFFFFFF); p2.polyline({ {4.f, 20.f}, {76.f, 20.f} }, Style().stroke(FILL).width(2));
        Canvas l6(80, 40, 0xFFFFFFFF); l6.line(4, 20, 76, 20, Style().stroke(FILL).width(6));
        Canvas p6(80, 40, 0xFFFFFFFF); p6.polyline({ {4.f, 20.f}, {76.f, 20.f} }, Style().stroke(FILL).width(6));

        const int tl2 = rowThickness(l2, 40), tp2 = rowThickness(p2, 40);
        const int tl6 = rowThickness(l6, 40), tp6 = rowThickness(p6, 40);

        board.drawScaled(l2, X + 125.0f, Y + 110.0f, 2.2f);
        board.drawScaled(p2, X + 125.0f, Y + 190.0f, 2.2f);
        board.drawScaled(l6, X + 125.0f, Y + 290.0f, 1.6f);
        board.drawScaled(p6, X + 125.0f, Y + 350.0f, 1.6f);
        board.text(X + 30, Y + 70, "line w=2", 11, DIM);
        board.text(X + 30, Y + 150, "polyline w=2", 11, DIM);
        board.text(X + 30, Y + 250, "line w=6", 11, DIM);
        board.text(X + 30, Y + 310, "polyline w=6", 11, DIM);

        const bool ok = (tl2 == tp2) && (tl6 == tp6);
        char line[128];
        std::snprintf(line, sizeof(line), "厚度 w2: %d vs %d    w6: %d vs %d", tl2, tp2, tl6, tp6);
        board.text(X + 16, Y + CH - 22, line, 12, ok ? GOOD : BAD);
    }

    // ================= ④ rect 尺寸精确 =================
    {
        const int X = 782, Y = 80, CW = 294, CH = 400;
        card(board, X, Y, CW, CH, "④ rect 尺寸精确", "声明多少就该画多少");

        const int sizes[] = { 10, 20, 48, 100 };
        int dy = Y + 90;
        bool ok = true;
        for (int i = 0; i < 4; ++i) {
            const int sz = sizes[i];
            Canvas t(140, 60, 0xFFFFFFFF);
            t.rect(20.f, 10.f, (float)sz, 40.f, Style().fill(FILL));
            const int got = spanX(t, 30);
            if (got != sz) ok = false;

            board.drawScaled(t, X + 215.0f, (float)dy + 18.0f, 0.92f);
            char line[96];
            std::snprintf(line, sizeof(line), "声明 %3d → 实测 %3d %s", sz, got, (got == sz) ? "√" : "×");
            board.text(X + 18, dy + 12, line, 12, (got == sz) ? GOOD : BAD);
            dy += 72;
        }
        board.text(X + 16, Y + CH - 22, ok ? "四种尺寸全部精确" : "存在偏差", 13, ok ? GOOD : BAD);
    }

    // ================= 底部说明 =================
    {
        const int X = 20, Y = 494, CW = W - 40, CH = 200;
        board.rect((float)X, (float)Y, (float)CW, (float)CH,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(X + 16, Y + 14, "这几块各自在验证什么", 15, INK, FontStyle::Bold);
        board.text(X + 16, Y + 48,  "① 抗锯齿的 50% 覆盖线是否落在同一条几何边界上 —— 曾出现圆内缩 0.5px、扇形外扩 0.5px、", 12, DIM);
        board.text(X + 16, Y + 70,  "   椭圆外扩 1.5px 的不一致。现在统一为 clamp(-sdf / AA)。", 12, DIM);
        board.text(X + 16, Y + 100, "② triangle 的填充曾用 2 - sdf 再被 inside_mask 清零，等于关掉抗锯齿，边缘全是台阶。", 12, DIM);
        board.text(X + 16, Y + 130, "③ polyline 的 outerEdge 曾比 line 多算半个像素，导致线条恒定粗 2 像素。", 12, DIM);
        board.text(X + 16, Y + 160, "④ Canvas::rect 走的是 roundRect，其填充同样用 2 - sdf，曾让每个矩形大 4 像素。", 12, DIM);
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

    Loop loop(W, H, "PA2D 渲染一致性看板");
    while (loop.next()) loop.present(board);
    return 0;
}
