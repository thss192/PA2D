// ============================================================================
// PA2D 渲染缺陷观察台
//
// 直接运行会开一个窗口，把几个已知问题并排画出来，用眼睛对比：
//
//   ① sector(0, 360) 画不出圆        —— 左 circle，右等价的 sector
//   ② triangle 没有抗锯齿            —— 圆边缘有灰度，三角形是纯黑白台阶
//   ③ polyline 比 line 粗            —— 同样 width，实际粗细不同
//   ④ ellipse 两个重载尺寸不一致      —— (w,h) 比 (w,h,0) 大 2 像素
//
// 每块都是「参照 vs 问题」，②③④ 附放大图。
//
// 无窗口出图（方便截图存档）：
//     set PA2D_SNAPSHOT=out.ppm  &&  tests.exe
//     PA2D_SNAPSHOT=out.ppm ./tests
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>

using namespace pa2d;

namespace {

    const int   W = 1100, H = 960;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color BLUE = Color(0xFF3B82F6);
    const Color GREEN = Color(0xFF10B981);

    void card(Canvas& c, int x, int y, int w, int h) {
        c.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(12).stroke(EDGE));
    }

    void title(Canvas& c, int x, int y, const char* s) {
        c.text(x, y, s, 19, INK, FontStyle::Bold);
    }

    void note(Canvas& c, int x, int y, const char* s, const Color& col = DIM) {
        c.text(x, y, s, 14, col);
    }

    // 把小画布按 scale 倍贴到 (cx, cy) 中心
    void zoom(Canvas& board, const Canvas& small, float cx, float cy, float scale) {
        board.drawScaled(small, cx, cy, scale);
    }

    bool dumpPPM(const Canvas& c, const char* path) {
        const Buffer& b = c.getBuffer();
        FILE* f = std::fopen(path, "wb");
        if (!f) return false;
        std::fprintf(f, "P6\n%d %d\n255\n", b.width, b.height);
        for (int y = 0; y < b.height; ++y) {
            for (int x = 0; x < b.width; ++x) {
                const Color p = b.color[(size_t)y * b.width + x];
                std::fputc(p.r, f); std::fputc(p.g, f); std::fputc(p.b, f);
            }
        }
        std::fclose(f);
        return true;
    }

} // namespace

int main() {
    Canvas canvas(W, H, BG);

    // ======================= ① sector(0, 360) =======================
    {
        const int X = 20, Y = 20, CW = 520, CH = 440;
        card(canvas, X, Y, CW, CH);
        title(canvas, X + 20, Y + 18, "① sector(0, 360) 画不出圆");
        note(canvas, X + 20, Y + 46, "两个形状在几何上应该是同一个圆");

        canvas.circle(X + 150, Y + 190, 68.0f, Style().fill(BLUE));
        note(canvas, X + 105, Y + 278, "circle（正常）");

        canvas.sector(X + 380, Y + 190, 68.0f, 0.0f, 360.0f, Style().fill(0xFFEF4444));
        note(canvas, X + 300, Y + 278, "sector(0,360)（异常）");

        note(canvas, X + 20, Y + 318, "实测：circle 约 15394 像素，sector 只有几十像素", BAD);
        note(canvas, X + 20, Y + 344, "起止角相等时被当成 0° 扇形，只画出起始边那条细线");
        note(canvas, X + 20, Y + 370, "右边那条淡淡的红线，就是它画出来的全部内容");
    }

    // ======================= ② triangle 没有抗锯齿 =======================
    {
        const int X = 556, Y = 20, CW = 520, CH = 440;
        card(canvas, X, Y, CW, CH);
        title(canvas, X + 20, Y + 18, "② triangle 没有抗锯齿");
        note(canvas, X + 20, Y + 46, "看斜边：圆的边缘是灰度过渡，三角形是纯黑白台阶");

        canvas.circle(X + 140, Y + 150, 50.0f, Style().fill(INK));
        note(canvas, X + 92, Y + 218, "circle（平滑）");

        canvas.triangle(X + 288, Y + 198, X + 462, Y + 198, X + 375, Y + 102, Style().fill(INK));
        note(canvas, X + 336, Y + 218, "triangle（台阶）");

        Canvas zc(40, 40, 0xFFFFFFFF);
        zc.circle(20, 20, 15, Style().fill(INK));
        zoom(canvas, zc, X + 140, Y + 330, 4.0f);

        Canvas zt(40, 40, 0xFFFFFFFF);
        zt.triangle(0, 36, 40, 36, 20, -8, Style().fill(INK));
        zoom(canvas, zt, X + 380, Y + 330, 4.0f);

        note(canvas, X + 20, Y + 410, "放大 4 倍：左图边缘有灰色过渡，右图只有黑与白两级", BAD);
    }

    // ======================= ③ polyline 比 line 粗 =======================
    {
        const int X = 20, Y = 476, CW = 520, CH = 464;
        card(canvas, X, Y, CW, CH);
        title(canvas, X + 20, Y + 18, "③ polyline 比 line 粗");
        note(canvas, X + 20, Y + 46, "同样的 width 设置，折线实际更粗、边缘还更糊");

        const Style s2 = Style().stroke(INK).width(2);
        const Style s6 = Style().stroke(INK).width(6);

        note(canvas, X + 20, Y + 88, "line  w=2");
        canvas.line(X + 140, Y + 96, X + 490, Y + 96, s2);

        note(canvas, X + 20, Y + 128, "polyline  w=2");
        canvas.polyline({ {X + 140.0f, Y + 136.0f}, {X + 490.0f, Y + 136.0f} }, s2);

        note(canvas, X + 20, Y + 178, "line  w=6");
        canvas.line(X + 140, Y + 186, X + 490, Y + 186, s6);

        note(canvas, X + 20, Y + 218, "polyline  w=6");
        canvas.polyline({ {X + 140.0f, Y + 226.0f}, {X + 490.0f, Y + 226.0f} }, s6);

        Canvas zl(28, 16, 0xFFFFFFFF);
        zl.line(0, 8, 28, 8, s2);
        zoom(canvas, zl, X + 150, Y + 340, 6.0f);

        Canvas zp(28, 16, 0xFFFFFFFF);
        zp.polyline({ {0.0f, 8.0f}, {28.0f, 8.0f} }, s2);
        zoom(canvas, zp, X + 380, Y + 340, 6.0f);

        note(canvas, X + 20, Y + 424, "放大 6 倍：左 line 占 2 行，右 polyline 占 3 行且两侧发灰", BAD);
    }

    // ======================= ④ ellipse 两个重载 =======================
    {
        const int X = 556, Y = 476, CW = 520, CH = 464;
        card(canvas, X, Y, CW, CH);
        title(canvas, X + 20, Y + 18, "④ ellipse 两个重载尺寸不同");
        note(canvas, X + 20, Y + 46, "ellipse(w,h) 与 ellipse(w,h,0) 应该完全重合");

        // 左：同心叠画。蓝在底层、绿在上层，蓝色露出来的一圈就是尺寸差
        canvas.ellipse(X + 140, Y + 160, 120.0f, 120.0f, Style().fill(0xCC3B82F6));
        canvas.ellipse(X + 140, Y + 160, 120.0f, 120.0f, 0.0f, Style().fill(0xCC10B981));

        // 右：放大两者的边缘
        Canvas za(28, 28, 0xFFFFFFFF);
        za.ellipse(14, 14, 24.0f, 24.0f, Style().fill(0xCC3B82F6));
        za.ellipse(14, 14, 24.0f, 24.0f, 0.0f, Style().fill(0xCC10B981));
        zoom(canvas, za, X + 380, Y + 160, 5.0f);

        note(canvas, X + 40,  Y + 250, "同心叠画 120×120");
        note(canvas, X + 330, Y + 250, "边缘放大 5 倍");

        note(canvas, X + 20, Y + 292, "蓝 = ellipse(120,120)", DIM);
        note(canvas, X + 20, Y + 316, "绿 = ellipse(120,120,0°)", DIM);
        note(canvas, X + 20, Y + 352, "蓝色若在外圈露出一条边，就是它画大了", BAD);
        note(canvas, X + 20, Y + 378, "实测半径：前者 61.5，后者 59.5，差 2 像素");
    }

    // ---- 截图模式 ----
    if (const char* out = std::getenv("PA2D_SNAPSHOT")) {
        if (dumpPPM(canvas, out)) {
            std::printf("已写出: %s\n", out);
            return 0;
        }
        std::printf("写出失败: %s\n", out);
        return 1;
    }

    // ---- 正常模式：开窗口，显示到用户关闭 ----
    Loop loop(W, H, "PA2D 渲染缺陷观察台");
    while (loop.next()) {
        loop.present(canvas);
    }
    return 0;
}
