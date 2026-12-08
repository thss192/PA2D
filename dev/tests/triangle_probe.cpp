// ============================================================================
// triangle 诊断台
//
// 三角形填充目前没有抗锯齿（边缘只有纯色和背景两种值）。这里把各种情形都
// 画出来，并统计「边缘过渡像素」的数量——有抗锯齿的形状，边缘一定存在介于
// 填充色与背景之间的中间值。
//
// 判断方式：统计画面里不同灰度级的数量。
//   1~2 级  → 硬边，没有抗锯齿
//   3 级以上 → 有过渡
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  triangle_probe.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <set>
#include <cmath>

using namespace pa2d;

namespace {

    const int   W = 1120, H = 980;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color OKC = Color(0xFF059669);
    const Color FILL = Color(0xFF2563EB);

    // 统计灰度级数（只看 R 通道；背景是纯白、填充是深色）
    int grayLevels(const Canvas& c) {
        const Buffer& b = c.getBuffer();
        std::set<int> s;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) s.insert(b.color[i].r);
        return (int)s.size();
    }

    // 统计"中间灰度"像素数（既不是纯白也不是纯填充色）
    long midPixels(const Canvas& c, int fillR) {
        const Buffer& b = c.getBuffer();
        long n = 0;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) {
            const int r = b.color[i].r;
            if (r != 255 && std::abs(r - fillR) > 8) ++n;
        }
        return n;
    }

    struct Cell {
        const char* label;
        const char* note;
    };

    void frame(Canvas& board, int x, int y, int w, int h, const char* title, const char* note) {
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 12, y + 10, title, 13, INK);
        if (note) board.text(x + 12, y + 30, note, 12, DIM);
        return;
    }

    // 在卡片里画一个形状并统计，返回灰度级数
    int statCell(Canvas& board, int x, int y, int w, int h,
                 const char* title, const char* note,
                 void (*draw)(Canvas&, int, int)) {
        frame(board, x, y, w, h, title, note);
        const int size = 120;
        Canvas cell(size, size, 0xFFFFFFFF);
        draw(cell, size, 0);
        board.blit(cell, x + (w - size) / 2, y + 44);

        const int lv = grayLevels(cell);
        const long mid = midPixels(cell, 0);
        char line[128];
        std::snprintf(line, sizeof(line), "灰度级 %d，过渡像素 %ld", lv, mid);
        const bool bad = (lv <= 2);
        board.text(x + 12, y + h - 24, line, 12, bad ? BAD : OKC);
        return lv;
    }

} // namespace

// ---- 各种绘制方式 ----
static void dTriFill(Canvas& c, int s, int) {
    c.triangle(s * 0.1f, s * 0.9f, s * 0.9f, s * 0.9f, s * 0.5f, s * 0.1f, Style().fill(FILL));
}
static void dTriStroke(Canvas& c, int s, int) {
    c.triangle(s * 0.1f, s * 0.9f, s * 0.9f, s * 0.9f, s * 0.5f, s * 0.1f,
        Style().stroke(INK).width(4));
}
static void dTriFillStroke(Canvas& c, int s, int) {
    c.triangle(s * 0.1f, s * 0.9f, s * 0.9f, s * 0.9f, s * 0.5f, s * 0.1f,
        Style().fill(FILL).stroke(INK).width(3));
}
static void dTriFlat(Canvas& c, int s, int) {
    // 几乎水平的边，最能看出台阶
    c.triangle(s * 0.05f, s * 0.5f, s * 0.95f, s * 0.55f, s * 0.5f, s * 0.85f,
        Style().fill(FILL));
}
static void dTriSharp(Canvas& c, int s, int) {
    // 细长锐角
    c.triangle(s * 0.05f, s * 0.5f, s * 0.95f, s * 0.48f, s * 0.95f, s * 0.52f,
        Style().fill(FILL));
}
static void dTriDegenerate(Canvas& c, int s, int) {
    // 三点共线（退化）
    c.triangle(s * 0.1f, s * 0.5f, s * 0.5f, s * 0.5f, s * 0.9f, s * 0.5f,
        Style().fill(FILL));
}

// ---- 参照物 ----
static void dCircle(Canvas& c, int s, int) {
    c.circle(s * 0.5f, s * 0.5f, s * 0.4f, Style().fill(INK));
}
static void dRect(Canvas& c, int s, int) {
    c.rect(s * 0.1f, s * 0.1f, s * 0.8f, s * 0.8f, Style().fill(INK));
}

int main() {
    Canvas board(W, H, BG);

    board.text(24, 18, "triangle 诊断台", 22, INK, FontStyle::Bold);
    board.text(24, 48, "判断标准：有抗锯齿的形状，边缘必然存在介于填充色与背景之间的中间灰度", 14, DIM);

    const int cw = 262, ch = 250, x0 = 26, y0 = 84;

    // 第 1 行：参照物
    statCell(board, x0,                  y0, cw, ch, "circle（参照）", "本来就有抗锯齿", dCircle);
    statCell(board, x0 + (cw + 14),      y0, cw, ch, "rect（参照）",   "本来就有抗锯齿", dRect);
    statCell(board, x0 + 2 * (cw + 14),  y0, cw, ch, "triangle 填充",  "当前问题所在",   dTriFill);
    statCell(board, x0 + 3 * (cw + 14),  y0, cw, ch, "triangle 描边",  "看描边是否平滑", dTriStroke);

    // 第 2 行：更多情形
    const int y1 = y0 + ch + 14;
    statCell(board, x0,                  y1, cw, ch, "triangle 填充+描边", "组合情形",     dTriFillStroke);
    statCell(board, x0 + (cw + 14),      y1, cw, ch, "triangle 近平边",   "水平边最易看出台阶", dTriFlat);
    statCell(board, x0 + 2 * (cw + 14),  y1, cw, ch, "triangle 细长锐角", "锐角尖端",     dTriSharp);
    statCell(board, x0 + 3 * (cw + 14),  y1, cw, ch, "triangle 三点共线", "退化情形应不画", dTriDegenerate);

    // 第 3 行：放大对比
    {
        const int y = y1 + ch + 14;
        const int x = x0, w = 2 * cw + 14, h = 210;
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 14, y + 10, "放大 6 倍：圆的一段弧 vs 三角形的斜边", 14, INK);

        Canvas zc(30, 30, 0xFFFFFFFF);
        zc.circle(15, 15, 12, Style().fill(INK));
        board.drawScaled(zc, x + 150.0f, y + 120.0f, 6.0f);

        Canvas zt(30, 30, 0xFFFFFFFF);
        zt.triangle(0, 26, 30, 26, 15, -4, Style().fill(FILL));
        board.drawScaled(zt, x + 380.0f, y + 120.0f, 6.0f);

        board.text(x + 20, y + 190, "左：圆的边缘有灰度过渡    右：三角形只有纯色台阶", 12, DIM);
    }

    // 第 4 行：结论
    {
        const int y = y1 + ch + 14;
        const int x = x0 + 2 * (cw + 14), w = 2 * cw + 14, h = 210;
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 14, y + 10, "原因", 14, INK, FontStyle::Bold);
        board.text(x + 14, y + 40,  "triangle.cpp 的填充 alpha 是 2 - sdf，之后再与 inside_mask 相与；", 12, DIM);
        board.text(x + 14, y + 62,  "inside_mask 在边界外侧为 0，把抗锯齿的过渡值整片清零，", 12, DIM);
        board.text(x + 14, y + 84,  "于是只剩「内部满色 / 外部透明」两种结果。", 12, DIM);
        board.text(x + 14, y + 116, "对照 circle：alpha = clamp(radius - dist)，边界处", 12, DIM);
        board.text(x + 14, y + 138, "自然产生 0~1 的过渡，所以平滑。", 12, DIM);
        board.text(x + 14, y + 172, "修复方向：填充不应再被 inside_mask 截断", 12, BAD);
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

    Loop loop(W, H, "PA2D triangle 诊断台");
    while (loop.next()) loop.present(board);
    return 0;
}