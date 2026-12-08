// ============================================================================
// PA2D 功能展示板
//
// 把每个绘图函数各画一格，配上函数签名。用途有两个：
//   1. 直观看到每个函数的效果（尤其是抗锯齿、半透明、尺寸是否准确）
//   2. 作为可视化回归 —— 改动后扫一眼就知道有没有画坏
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  showcase.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

using namespace pa2d;

namespace {

    const int   W = 1160, H = 1390;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BLUE = Color(0xFF3B82F6);
    const Color GREEN = Color(0xFF10B981);
    const Color AMBER = Color(0xFFF59E0B);
    const Color ROSE = Color(0xFFEF4444);
    const Color VIOLET = Color(0xFF8B5CF6);

    const int CELL_W = 220, CELL_H = 250, GAP = 10;

    // 画一个格子：标题 + 图形 + 调用签名
    void cell(Canvas& b, int col, int row, const char* title, const char* sig,
              void (*draw)(Canvas&, int, int)) {
        const int x = 10 + col * (CELL_W + GAP);
        const int y = 60 + row * (CELL_H + GAP);

        b.rect((float)x, (float)y, (float)CELL_W, (float)CELL_H,
            Style().fill(CARD).radius(8).stroke(EDGE));
        b.text(x + 10, y + 8, title, 13, INK, FontStyle::Bold);
        draw(b, x, y);
        b.text(x + 10, y + CELL_H - 20, sig, 10, DIM);
    }

    // 常用的居中绘制区域
    inline int cx(int x) { return x + CELL_W / 2; }
    inline int cy(int y) { return y + 130; }

    // 棋盘格底，用来看清 alpha
    void checker(Canvas& b, int x, int y, int w, int h, int cs = 8) {
        for (int j = 0; j * cs < h; ++j)
            for (int i = 0; i * cs < w; ++i)
                b.rect((float)(x + i * cs), (float)(y + j * cs), (float)cs, (float)cs,
                    Style().fill(((i + j) & 1) ? 0xFFD1D5DB : 0xFFFFFFFF));
    }

    // ---------------- 基本图元 ----------------

    void dLine(Canvas& b, int x, int y) {
        b.line((float)(x + 30), (float)(cy(y) - 30), (float)(x + 190), (float)(cy(y) + 30),
            Style().stroke(BLUE).width(5));
    }
    void dPolyline(Canvas& b, int x, int y) {
        b.polyline({ {x + 25.f, cy(y) + 20.f}, {x + 70.f, cy(y) - 35.f},
                     {x + 120.f, cy(y) + 30.f}, {x + 195.f, cy(y) - 40.f} },
            Style().stroke(GREEN).width(5));
    }
    void dRect(Canvas& b, int x, int y) {
        b.rect((float)(x + 35), (float)(cy(y) - 45), 150.f, 90.f,
            Style().fill(AMBER).stroke(INK).width(2));
    }
    void dRoundRect(Canvas& b, int x, int y) {
        b.rect((float)(x + 35), (float)(cy(y) - 45), 150.f, 90.f,
            Style().fill(VIOLET).radius(20));
    }
    void dCircle(Canvas& b, int x, int y) {
        b.circle((float)cx(x), (float)cy(y), 52.f, Style().fill(ROSE));
    }
    void dEllipse(Canvas& b, int x, int y) {
        b.ellipse((float)cx(x), (float)cy(y), 160.f, 90.f, Style().fill(BLUE));
    }
    void dEllipseRot(Canvas& b, int x, int y) {
        b.ellipse((float)cx(x), (float)cy(y), 160.f, 70.f, 30.f, Style().fill(GREEN));
    }
    void dTriangle(Canvas& b, int x, int y) {
        b.triangle((float)(x + 30), (float)(cy(y) + 50), (float)(x + 190), (float)(cy(y) + 50),
                   (float)cx(x), (float)(cy(y) - 55), Style().fill(AMBER));
    }
    void dPolygon(Canvas& b, int x, int y) {
        std::vector<Point> star;
        for (int i = 0; i < 5; ++i) {
            const float a1 = -1.5708f + i * 1.2566f;
            star.push_back({ cx(x) + 55 * std::cos(a1), cy(y) + 55 * std::sin(a1) });
            const float a2 = a1 + 0.6283f;
            star.push_back({ cx(x) + 22 * std::cos(a2), cy(y) + 22 * std::sin(a2) });
        }
        b.polygon(star, Style().fill(ROSE));
    }
    void dSectorFill(Canvas& b, int x, int y) {
        b.sector((float)cx(x), (float)cy(y), 55.f, 30.f, 200.f, Style().fill(BLUE));
    }
    void dSectorFull(Canvas& b, int x, int y) {
        b.sector((float)cx(x), (float)cy(y), 55.f, 0.f, 360.f, Style().fill(GREEN));
    }
    void dSectorNeg(Canvas& b, int x, int y) {
        b.sector((float)cx(x), (float)cy(y), 55.f, -45.f, 45.f, Style().fill(AMBER));
    }
    void dSectorStroke(Canvas& b, int x, int y) {
        b.sector((float)cx(x), (float)cy(y), 55.f, 200.f, 340.f,
            Style().stroke(INK).width(4));
    }

    // ---------------- 图像操作 ----------------

    void makeSprite(Canvas& s) {
        // 带透明边缘的小图：红色方块 + 中心黄点
        s.rect(3, 3, 10, 10, Style().fill(0xFFFF0000));
        s.circle(8, 8, 2.5f, Style().fill(0xFFFFFF00));
    }

    void dScaled(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000);
        makeSprite(s);
        checker(b, x + 55, cy(y) - 50, 110, 100, 10);
        Canvas big = s.scaled(6.0f);
        b.alphaBlend(big, x + 55, cy(y) - 50);
    }
    void dRotated(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000);
        makeSprite(s);
        checker(b, x + 55, cy(y) - 50, 110, 100, 10);
        Canvas big = s.scaled(5.0f);
        Canvas r = big.rotated(30.0f);
        b.alphaBlend(r, x + 60, cy(y) - 45);
    }
    void dDrawScaled(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000);
        makeSprite(s);
        checker(b, x + 40, cy(y) - 50, 140, 100, 10);
        b.drawScaled(s, (float)cx(x), (float)cy(y), 5.0f);
    }
    void dDrawRotated(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000);
        makeSprite(s);
        checker(b, x + 40, cy(y) - 50, 140, 100, 10);
        Canvas big = s.scaled(5.0f);
        b.drawRotated(big, (float)cx(x), (float)cy(y), 25.0f);
    }

    // ---------------- 混合 ----------------

    void dAlphaBlend(Canvas& b, int x, int y) {
        checker(b, x + 30, cy(y) - 45, 160, 90, 10);
        Canvas src(40, 40, 0x80FF0000);
        b.alphaBlend(src, x + 55, cy(y) - 20);
        Canvas src2(40, 40, 0x800000FF);
        b.alphaBlend(src2, x + 110, cy(y) - 20);
    }
    void dBlendModes(Canvas& b, int x, int y) {
        b.rect((float)(x + 20), (float)(cy(y) - 40), 180.f, 80.f, Style().fill(0xFF1E293B));
        Canvas s(40, 40, 0xFFFF8800);
        b.alphaBlend(s, x + 30, cy(y) - 20);
        b.addBlend(s, x + 80, cy(y) - 20);
        b.multiplyBlend(s, x + 130, cy(y) - 20);
    }
    void dSemiOverlap(Canvas& b, int x, int y) {
        checker(b, x + 25, cy(y) - 45, 170, 90, 10);
        b.circle((float)(cx(x) - 20), (float)cy(y), 40.f, Style().fill(0x8000AAFF));
        b.circle((float)(cx(x) + 20), (float)cy(y), 40.f, Style().fill(0x80FF00AA));
    }

    // ---------------- 文字 ----------------

    void dText(Canvas& b, int x, int y) {
        b.text(x + 15, cy(y) - 30, "text()", 22, INK);
        b.text(x + 15, cy(y) + 5, "自动换行的\n多行文字", 14, DIM);
    }
    void dTextCentered(Canvas& b, int x, int y) {
        b.circle((float)cx(x), (float)cy(y), 45.f, Style().fill(0xFFE0E7FF));
        b.textCentered((float)cx(x), (float)cy(y), "居中", 20, INK);
    }
    void dTextFit(Canvas& b, int x, int y) {
        b.rect((float)(x + 25), (float)(cy(y) - 40), 170.f, 80.f,
            Style().stroke(EDGE).width(1));
        b.textInRect(x + 25, cy(y) - 40, 170, 80,
            "这段文字会自动换行并居中显示", 14, INK);
    }

    // ---------------- 描边风格 ----------------

    void dStrokeWidths(Canvas& b, int x, int y) {
        for (int i = 0; i < 5; ++i) {
            b.line((float)(x + 25), (float)(cy(y) - 40 + i * 20),
                   (float)(x + 195), (float)(cy(y) - 40 + i * 20),
                   Style().stroke(INK).width((float)(i + 1)));
        }
    }
    void dFillOpacity(Canvas& b, int x, int y) {
        for (int i = 0; i < 5; ++i) {
            const uint32_t a = static_cast<uint32_t>(255 - i * 50) << 24;
            b.circle((float)(x + 40 + i * 35), (float)cy(y), 18.f, Style().fill(a | 0x003B82F6));
        }
    }

    void dSectorRing(Canvas& b, int x, int y) {
        // 环形图：典型的扇形用法
        const float ang[] = { 0, 80, 160, 240, 310, 360 };
        const Color cols[] = { BLUE, GREEN, AMBER, ROSE, VIOLET };
        for (int i = 0; i < 5; ++i) {
            b.sector((float)cx(x), (float)cy(y), 55.f, ang[i], ang[i + 1],
                Style().fill(cols[i]));
        }
        b.circle((float)cx(x), (float)cy(y), 22.f, Style().fill(CARD));
    }

} // namespace

int main() {
    Canvas board(W, H, BG);

    board.text(20, 16, "PA2D 功能展示板", 22, INK, FontStyle::Bold);
    board.text(20, 44, "每格一个绘图函数，附调用签名；棋盘格底用来观察 alpha", 12, DIM);

    // 第 1 行：基本图元
    cell(board, 0, 0, "直线", "line(x0,y0,x1,y1,style)", dLine);
    cell(board, 1, 0, "折线", "polyline({pts},style)", dPolyline);
    cell(board, 2, 0, "矩形", "rect(x,y,w,h,style)", dRect);
    cell(board, 3, 0, "圆角矩形", "rect(...,radius(r))", dRoundRect);
    cell(board, 4, 0, "圆", "circle(cx,cy,r,style)", dCircle);

    // 第 2 行：曲线与多边形
    cell(board, 0, 1, "椭圆", "ellipse(cx,cy,w,h,style)", dEllipse);
    cell(board, 1, 1, "旋转椭圆", "ellipse(cx,cy,w,h,angle,style)", dEllipseRot);
    cell(board, 2, 1, "三角形", "triangle(x0,y0,x1,y1,x2,y2,style)", dTriangle);
    cell(board, 3, 1, "多边形（自相交）", "polygon({pts},style)", dPolygon);
    cell(board, 4, 1, "扇形（环形图）", "sector(cx,cy,r,a0,a1,style)", dSectorRing);

    // 第 3 行：扇形四种写法
    cell(board, 0, 2, "扇形 30°~200°", "sector(cx,cy,r,30,200)", dSectorFill);
    cell(board, 1, 2, "扇形整圆", "sector(cx,cy,r,0,360)", dSectorFull);
    cell(board, 2, 2, "扇形负角度", "sector(cx,cy,r,-45,45)", dSectorNeg);
    cell(board, 3, 2, "扇形描边", "sector(...).stroke().width(4)", dSectorStroke);
    cell(board, 4, 2, "线宽 1~5", "stroke().width(n)", dStrokeWidths);

    // 第 4 行：图像操作
    cell(board, 0, 3, "缩放", "canvas.scaled(6.0f)", dScaled);
    cell(board, 1, 3, "旋转", "canvas.rotated(30)", dRotated);
    cell(board, 2, 3, "绘制缩放图", "drawScaled(src,cx,cy,5)", dDrawScaled);
    cell(board, 3, 3, "绘制旋转图", "drawRotated(src,cx,cy,25)", dDrawRotated);
    cell(board, 4, 3, "半透明叠加", "fill(0x80xxxxxx)", dSemiOverlap);

    // 第 5 行：混合与文字
    cell(board, 0, 4, "透明度混合", "alphaBlend(src,x,y)", dAlphaBlend);
    cell(board, 1, 4, "混合模式对比", "alpha / add / multiply", dBlendModes);
    cell(board, 2, 4, "填充透明度", "fill(alpha|rgb)", dFillOpacity);
    cell(board, 3, 4, "文字", "text / textCentered / textInRect", dText);
    cell(board, 4, 4, "文字适配矩形", "textInRect(x,y,w,h,...)", dTextFit);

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

    Loop loop(W, H, "PA2D 功能展示板");
    while (loop.next()) loop.present(board);
    return 0;
}