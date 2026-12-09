// ============================================================================
// PA2D 功能展示板（分页版）
//
// 每个绘图函数各占一格，配函数签名；棋盘格底用来观察 alpha。
// 一页放 8 个，共 7 页 —— 单页尺寸按 1080p 屏幕设计，不会超出屏幕。
//
// 操作：
//   ← →      上一页 / 下一页
//   1 ~ 7    直接跳到第 N 页
//   Home/End 首页 / 末页
//
// 无窗口出图（可指定页）：
//   set PA2D_SNAPSHOT=out.ppm  &&  set PA2D_PAGE=3  &&  showcase.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

using namespace pa2d;

namespace {

    // 单页尺寸：按 1080p 屏幕设计
    const int   W = 1120, H = 800;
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
    const Color CYAN = Color(0xFF06B6D4);
    const Color SLATE = Color(0xFF475569);

    const int MARGIN = 10, GAP = 10, HEADER = 56, FOOTER = 34;
    const int COLS = 4, ROWS = 2;
    const int CW = (W - 2 * MARGIN - (COLS - 1) * GAP) / COLS;              // 267
    const int CH = (H - HEADER - FOOTER - 2 * MARGIN - (ROWS - 1) * GAP) / ROWS;

    using DrawFn = void (*)(Canvas&, int, int);

    struct Demo {
        const char* title;
        const char* sig;
        DrawFn      fn;
    };

    struct Page {
        const char* title;
        const char* sub;
        const Demo* demos;
        int         count;
    };

    // 格子的左上角
    inline int cellX(int idx) { return MARGIN + (idx % COLS) * (CW + GAP); }
    inline int cellY(int idx) { return HEADER + (idx / COLS) * (CH + GAP); }

    inline int midX(int x) { return x + CW / 2; }
    inline int midY(int y) { return y + CH / 2 + 10; }

    // 棋盘格底，用来看清 alpha
    void checker(Canvas& b, int x, int y, int w, int h, int cs = 10) {
        for (int j = 0; j * cs < h; ++j)
            for (int i = 0; i * cs < w; ++i)
                b.rect((float)(x + i * cs), (float)(y + j * cs), (float)cs, (float)cs,
                    Style().fill(((i + j) & 1) ? 0xFFD1D5DB : 0xFFFFFFFF));
    }

    // 带透明边缘的测试精灵：红底 + 黄心
    void makeSprite(Canvas& s) {
        s.rect(3, 3, 10, 10, Style().fill(0xFFFF0000));
        s.circle(8, 8, 2.5f, Style().fill(0xFFFFFF00));
    }

    void spriteCell(Canvas& b, int x, int y, const Canvas& img) {
        const int w = img.getBuffer().width, h = img.getBuffer().height;
        const int px = midX(x) - w / 2, py = midY(y) - h / 2;
        checker(b, px - 6, py - 6, w + 12, h + 12, 10);
        b.alphaBlend(img, px, py);
    }

    // ======================= 第 1 页：基本图形 =======================

    void dLine(Canvas& b, int x, int y) {
        b.line((float)(x + 30), (float)(midY(y) - 45), (float)(x + CW - 30), (float)(midY(y) + 45),
            Style().stroke(BLUE).width(6));
    }
    void dPolyline(Canvas& b, int x, int y) {
        b.polyline({ {x + 30.f, midY(y) + 40.f}, {x + 90.f, midY(y) - 50.f},
                     {x + 160.f, midY(y) + 40.f}, {x + CW - 30.f, midY(y) - 50.f} },
            Style().stroke(GREEN).width(6));
    }
    void dRectFill(Canvas& b, int x, int y) {
        b.rect((float)(x + 40), (float)(midY(y) - 60), (float)(CW - 80), 120.f,
            Style().fill(AMBER));
    }
    void dRectBoth(Canvas& b, int x, int y) {
        b.rect((float)(x + 40), (float)(midY(y) - 60), (float)(CW - 80), 120.f,
            Style().fill(0xFFFEF3C7).stroke(INK).width(3));
    }
    void dRoundRect(Canvas& b, int x, int y) {
        b.rect((float)(x + 40), (float)(midY(y) - 60), (float)(CW - 80), 120.f,
            Style().fill(VIOLET).radius(24));
    }
    void dCircleFill(Canvas& b, int x, int y) {
        b.circle((float)midX(x), (float)midY(y), 65.f, Style().fill(ROSE));
    }
    void dCircleStroke(Canvas& b, int x, int y) {
        b.circle((float)midX(x), (float)midY(y), 65.f, Style().stroke(CYAN).width(8));
    }
    void dEllipse(Canvas& b, int x, int y) {
        b.ellipse((float)midX(x), (float)midY(y), (float)(CW - 60), 120.f, Style().fill(BLUE));
    }

    const Demo kPage1[] = {
        { "直线 line",       "line(x0,y0,x1,y1,style)", dLine },
        { "折线 polyline",   "polyline({pts},style)",   dPolyline },
        { "矩形（填充）",     "fill(color)",             dRectFill },
        { "矩形（填充+描边）", "fill + stroke().width(3)", dRectBoth },
        { "圆角矩形",         "radius(24)",              dRoundRect },
        { "圆（填充）",       "circle(cx,cy,r,style)",   dCircleFill },
        { "圆（描边）",       "stroke().width(8)",       dCircleStroke },
        { "椭圆",             "ellipse(cx,cy,w,h,style)", dEllipse },
    };

    // ======================= 第 2 页：多边形与曲线 =======================

    void dTriangleFill(Canvas& b, int x, int y) {
        b.triangle((float)(x + 50), (float)(midY(y) + 65), (float)(x + CW - 50), (float)(midY(y) + 65),
                   (float)midX(x), (float)(midY(y) - 70), Style().fill(AMBER));
    }
    void dTriangleStroke(Canvas& b, int x, int y) {
        b.triangle((float)(x + 50), (float)(midY(y) + 65), (float)(x + CW - 50), (float)(midY(y) + 65),
                   (float)midX(x), (float)(midY(y) - 70), Style().stroke(INK).width(5));
    }
    void dPolygonConvex(Canvas& b, int x, int y) {
        std::vector<Point> v;
        for (int i = 0; i < 6; ++i) {
            const float a = i * 1.0472f;
            v.push_back({ (float)midX(x) + 70 * std::cos(a), (float)midY(y) + 70 * std::sin(a) });
        }
        b.polygon(v, Style().fill(GREEN));
    }
    void dPolygonStar(Canvas& b, int x, int y) {
        std::vector<Point> v;
        for (int i = 0; i < 5; ++i) {
            const float a1 = -1.5708f + i * 1.2566f;
            v.push_back({ (float)midX(x) + 70 * std::cos(a1), (float)midY(y) + 70 * std::sin(a1) });
            const float a2 = a1 + 0.6283f;
            v.push_back({ (float)midX(x) + 28 * std::cos(a2), (float)midY(y) + 28 * std::sin(a2) });
        }
        b.polygon(v, Style().fill(ROSE));
    }
    void dEllipseRot(Canvas& b, int x, int y) {
        b.ellipse((float)midX(x), (float)midY(y), (float)(CW - 60), 90.f, 30.f, Style().fill(VIOLET));
    }
    void dPolylineClosed(Canvas& b, int x, int y) {
        b.polyline({ {midX(x) - 55.f, midY(y) - 55.f}, {midX(x) + 60.f, midY(y) - 30.f},
                     {midX(x) + 30.f, midY(y) + 65.f}, {midX(x) - 65.f, midY(y) + 35.f} },
            Style().stroke(CYAN).width(5), true);
    }
    void dRoundTri(Canvas& b, int x, int y) {
        // 圆与椭圆的同尺寸对照
        b.circle((float)(midX(x) - 55), (float)midY(y), 50.f, Style().fill(BLUE));
        b.ellipse((float)(midX(x) + 65), (float)midY(y), 100.f, 100.f, Style().fill(ROSE));
    }
    void dManyPoly(Canvas& b, int x, int y) {
        // 星形 + 内接星形：验证 nonzero 环绕
        std::vector<Point> v;
        for (int i = 0; i < 5; ++i) {
            const float a1 = -1.5708f + i * 1.2566f;
            v.push_back({ (float)midX(x) + 70 * std::cos(a1), (float)midY(y) + 70 * std::sin(a1) });
            const float a2 = a1 + 0.6283f;
            v.push_back({ (float)midX(x) + 28 * std::cos(a2), (float)midY(y) + 28 * std::sin(a2) });
        }
        b.polygon(v, Style().fill(0xFFFDE68A).stroke(INK).width(3));
    }

    const Demo kPage2[] = {
        { "三角形（填充）",   "triangle(...,style)",     dTriangleFill },
        { "三角形（描边）",   "stroke().width(5)",       dTriangleStroke },
        { "多边形（凸六边形）", "polygon({6 pts})",       dPolygonConvex },
        { "多边形（自相交星）", "polygon({10 pts})",      dPolygonStar },
        { "旋转椭圆",         "ellipse(cx,cy,w,h,30°)",  dEllipseRot },
        { "闭合折线",         "polyline({pts},s,true)",  dPolylineClosed },
        { "圆 vs 椭圆同尺寸",  "circle(r=50) / ellipse(100,100)", dRoundTri },
        { "星形（填充+描边）", "nonzero 环绕",            dManyPoly },
    };

    // ======================= 第 3 页：扇形专题 =======================

    void dSectorFull(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, 0.f, 360.f, Style().fill(GREEN));
    }
    void dSectorQuarter(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, 0.f, 90.f, Style().fill(BLUE));
    }
    void dSectorMid(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, 30.f, 200.f, Style().fill(AMBER));
    }
    void dSectorNeg(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, -45.f, 45.f, Style().fill(ROSE));
    }
    void dSectorWrap(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, 350.f, 20.f, Style().fill(VIOLET));
    }
    void dSectorStroke(Canvas& b, int x, int y) {
        b.sector((float)midX(x), (float)midY(y), 70.f, 200.f, 340.f, Style().stroke(INK).width(5));
    }
    void dRing(Canvas& b, int x, int y) {
        const float ang[] = { 0, 80, 160, 240, 310, 360 };
        const Color cols[] = { BLUE, GREEN, AMBER, ROSE, VIOLET };
        for (int i = 0; i < 5; ++i)
            b.sector((float)midX(x), (float)midY(y), 70.f, ang[i], ang[i + 1], Style().fill(cols[i]));
        b.circle((float)midX(x), (float)midY(y), 28.f, Style().fill(CARD));
    }
    void dTile(Canvas& b, int x, int y) {
        const Color cols[] = { BLUE, CYAN, GREEN, AMBER, ROSE, VIOLET, SLATE, INK };
        for (int i = 0; i < 8; ++i)
            b.sector((float)midX(x), (float)midY(y), 72.f, i * 45.f, (i + 1) * 45.f,
                Style().fill(cols[i]));
    }

    const Demo kPage3[] = {
        { "扇形 0°→360°",  "画的是整圆",              dSectorFull },
        { "扇形 0°→90°",   "四分之一",                dSectorQuarter },
        { "扇形 30°→200°", "普通扇形",                dSectorMid },
        { "扇形 -45°→45°", "负角度起步",              dSectorNeg },
        { "扇形 350°→20°", "首尾倒置，环绕",          dSectorWrap },
        { "扇形（描边）",   "stroke().width(5)",       dSectorStroke },
        { "环形图",         "5 个扇形 + 中心挖白",      dRing },
        { "8 块拼圆",       "相邻扇形应严丝合缝",       dTile },
    };

    // ======================= 第 4 页：图像变换 =======================

    void dScaled(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        spriteCell(b, x, y, s.scaled(5.0f));
    }
    void dResized(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        spriteCell(b, x, y, s.resized(100, 60));
    }
    void dRotated(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        spriteCell(b, x, y, s.scaled(4.0f).rotated(30.0f));
    }
    void dTransformed(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        spriteCell(b, x, y, s.transformed(4.0f, 20.0f));
    }
    void dCropped(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        spriteCell(b, x, y, s.cropped(3, 3, 10, 10).scaled(8.0f));
    }
    void dDrawScaled(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        checker(b, midX(x) - 75, midY(y) - 60, 150, 120, 10);
        b.drawScaled(s, (float)midX(x), (float)midY(y), 5.0f);
    }
    void dDrawRotated(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        Canvas big = s.scaled(4.0f);
        checker(b, midX(x) - 80, midY(y) - 65, 160, 130, 10);
        b.drawRotated(big, (float)midX(x), (float)midY(y), 25.0f);
    }
    void dBlitVsBlend(Canvas& b, int x, int y) {
        Canvas s(16, 16, 0x00000000); makeSprite(s);
        Canvas big = s.scaled(4.0f);
        checker(b, midX(x) - 130, midY(y) - 45, 120, 90, 10);
        checker(b, midX(x) + 10, midY(y) - 45, 120, 90, 10);
        b.blit(big, midX(x) - 110, midY(y) - 30);          // 原始拷贝：透明处变黑
        b.alphaBlend(big, midX(x) + 30, midY(y) - 30);     // 按 alpha 合成
        b.text(midX(x) - 120, midY(y) + 55, "blit", 12, DIM);
        b.text(midX(x) + 20, midY(y) + 55, "alphaBlend", 12, DIM);
    }

    const Demo kPage4[] = {
        { "缩放 scaled",     "canvas.scaled(5.0f)",          dScaled },
        { "改变尺寸 resized", "canvas.resized(100,60)",       dResized },
        { "旋转 rotated",    "canvas.rotated(30)",           dRotated },
        { "缩放+旋转",       "canvas.transformed(4,20)",     dTransformed },
        { "裁剪 cropped",    "canvas.cropped(3,3,10,10)",    dCropped },
        { "绘制缩放图",       "drawScaled(src,cx,cy,5)",      dDrawScaled },
        { "绘制旋转图",       "drawRotated(src,cx,cy,25)",    dDrawRotated },
        { "blit 与 alphaBlend", "前者不看 alpha",             dBlitVsBlend },
    };

    // ======================= 第 5 页：混合模式 =======================

    // 统一的底色 + 前景，方便横向对比
    void blendCell(Canvas& b, int x, int y,
                   Canvas& (Canvas::*op)(const Canvas&, int, int, int)) {
        b.rect((float)(x + 30), (float)(midY(y) - 60), (float)(CW - 60), 120.f,
            Style().fill(0xFF1E293B));
        Canvas fg(60, 60, 0xCCFF8800);
        (b.*op)(fg, x + 100, midY(y) - 30, 255);
    }

    void dAlpha(Canvas& b, int x, int y)  { blendCell(b, x, y, &Canvas::alphaBlend); }
    void dAdd(Canvas& b, int x, int y)    { blendCell(b, x, y, &Canvas::addBlend); }
    void dMultiply(Canvas& b, int x, int y) { blendCell(b, x, y, &Canvas::multiplyBlend); }
    void dScreen(Canvas& b, int x, int y) { blendCell(b, x, y, &Canvas::screenBlend); }
    void dOverlay(Canvas& b, int x, int y) { blendCell(b, x, y, &Canvas::overlayBlend); }
    void dDestAlpha(Canvas& b, int x, int y) { blendCell(b, x, y, &Canvas::destAlphaBlend); }

    void dFadeChain(Canvas& b, int x, int y) {
        checker(b, x + 30, midY(y) - 60, CW - 60, 120, 10);
        for (int i = 0; i < 6; ++i) {
            Canvas s(40, 40, (uint32_t)(0x30u << 24) | 0x00FF0000u);
            b.alphaBlend(s, x + 45 + i * 24, midY(y) - 20);
        }
    }
    void dOpacityParam(Canvas& b, int x, int y) {
        b.rect((float)(x + 30), (float)(midY(y) - 60), (float)(CW - 60), 120.f,
            Style().fill(0xFF0F172A));
        for (int i = 0; i < 6; ++i) {
            Canvas s(30, 120, 0xFFFF0000);
            b.alphaBlend(s, x + 40 + i * 34, midY(y) - 60, 255 - i * 45);
        }
    }

    const Demo kPage5[] = {
        { "alphaBlend",    "按 alpha 合成（默认）", dAlpha },
        { "addBlend",      "相加变亮",              dAdd },
        { "multiplyBlend", "相乘变暗",              dMultiply },
        { "screenBlend",   "滤色变亮",              dScreen },
        { "overlayBlend",  "叠加对比",              dOverlay },
        { "destAlphaBlend", "按目标 alpha",          dDestAlpha },
        { "半透明叠加链",   "6 层 30% 红",           dFadeChain },
        { "透明度参数",     "alphaBlend(...,n)",     dOpacityParam },
    };

    // ======================= 第 6 页：文字 =======================

    void dSizes(Canvas& b, int x, int y) {
        const int sizes[] = { 12, 16, 22, 30 };
        int dy = midY(y) - 70;
        for (int s : sizes) {
            b.text(x + 24, dy, "PA2D 字体", s, INK);
            dy += s + 12;
        }
    }
    void dCentered(Canvas& b, int x, int y) {
        b.circle((float)midX(x), (float)midY(y), 75.f, Style().fill(0xFFE0E7FF));
        b.textCentered((float)midX(x), (float)midY(y), "居中显示", 20, INK);
    }
    void dInRect(Canvas& b, int x, int y) {
        b.rect((float)(x + 30), (float)(midY(y) - 70), (float)(CW - 60), 140.f,
            Style().stroke(EDGE).width(1));
        b.textInRect(x + 30, midY(y) - 70, CW - 60, 140,
            "这段文字会自动换行，并在矩形内居中显示，不会溢出边界。", 15, INK);
    }
    void dFitRect(Canvas& b, int x, int y) {
        b.rect((float)(x + 30), (float)(midY(y) - 70), (float)(CW - 60), 140.f,
            Style().stroke(EDGE).width(1));
        b.textFitRect(x + 30, midY(y) - 70, CW - 60, 140,
            "自动缩小字号以容纳全部文字", 40, INK);
    }
    void dBold(Canvas& b, int x, int y) {
        b.text(x + 24, midY(y) - 40, "Regular 常规", 18, INK, FontStyle::Regular);
        b.text(x + 24, midY(y),      "Bold 粗体",    18, INK, FontStyle::Bold);
        b.text(x + 24, midY(y) + 40, "Italic 斜体",  18, INK, FontStyle::Italic);
    }
    void dColors(Canvas& b, int x, int y) {
        const char* words[] = { "红", "绿", "蓝", "紫", "橙", "青" };
        const Color cols[] = { ROSE, GREEN, BLUE, VIOLET, AMBER, CYAN };
        for (int i = 0; i < 6; ++i)
            b.text(x + 24 + (i % 3) * 78, midY(y) - 30 + (i / 3) * 50, words[i], 34, cols[i]);
    }
    void dMixed(Canvas& b, int x, int y) {
        b.text(x + 24, midY(y) - 40, "中文 English 混排 123", 16, INK);
        b.text(x + 24, midY(y),      "全角标点：，。！？", 16, DIM);
        b.text(x + 24, midY(y) + 40, "符号：← → ↑ ↓ ★ ☆", 16, DIM);
    }
    void dWrap(Canvas& b, int x, int y) {
        b.text(x + 24, midY(y) - 70,
            "很长的文字会在空格处\n自动换行，也可以手动\n用换行符控制断行位置。",
            14, INK);
    }

    const Demo kPage6[] = {
        { "字号",           "text(...,fontSize)",        dSizes },
        { "居中文字",       "textCentered(cx,cy,...)",   dCentered },
        { "文字填入矩形",   "textInRect(x,y,w,h,...)",   dInRect },
        { "字号自适应",     "textFitRect(x,y,w,h,...)",  dFitRect },
        { "字体样式",       "FontStyle::Bold/Italic",    dBold },
        { "文字颜色",       "text(...,color)",           dColors },
        { "中英混排",       "UTF-8 / UTF-16",            dMixed },
        { "自动换行",       "text() 内置换行",            dWrap },
    };

    // ======================= 第 7 页：综合示例 =======================

    void dCard(Canvas& b, int x, int y) {
        // 一张卡片：圆角背景 + 阴影 + 标题 + 正文
        b.rect((float)(x + 30), (float)(midY(y) - 65), (float)(CW - 60), 140.f,
            Style().fill(0x22000000).radius(14));
        b.rect((float)(x + 26), (float)(midY(y) - 70), (float)(CW - 60), 140.f,
            Style().fill(CARD).radius(14).stroke(EDGE));
        b.text(x + 46, midY(y) - 44, "卡片标题", 18, INK, FontStyle::Bold);
        b.text(x + 46, midY(y) - 16, "正文说明文字", 13, DIM);
        b.rect((float)(x + 46), (float)(midY(y) + 14), 100.f, 30.f,
            Style().fill(BLUE).radius(8));
        b.textCentered((float)(x + 96), (float)(midY(y) + 29), "按钮", 13, 0xFFFFFFFF);
    }
    void dProgress(Canvas& b, int x, int y) {
        for (int i = 0; i < 3; ++i) {
            const float p = 0.25f + i * 0.3f;
            const int py = midY(y) - 50 + i * 50;
            b.rect((float)(x + 30), (float)py, (float)(CW - 60), 22.f,
                Style().fill(0xFFE2E8F0).radius(11));
            b.rect((float)(x + 30), (float)py, (CW - 60) * p, 22.f,
                Style().fill(i == 1 ? GREEN : BLUE).radius(11));
            b.text(x + 30, py - 20, i == 1 ? "进度 55%" : (i == 0 ? "进度 25%" : "进度 85%"),
                11, DIM);
        }
    }
    void dMiniChart(Canvas& b, int x, int y) {
        // 折线 + 柱状
        const float vals[] = { 0.4f, 0.7f, 0.5f, 0.9f, 0.6f, 0.8f };
        for (int i = 0; i < 6; ++i) {
            b.rect((float)(x + 40 + i * 32), (float)(midY(y) + 60 - vals[i] * 110),
                22.f, vals[i] * 110, Style().fill(0xFF93C5FD).radius(3));
        }
        std::vector<Point> pts;
        for (int i = 0; i < 6; ++i)
            pts.push_back({ x + 51.f + i * 32.f, midY(y) + 55 - vals[i] * 110.f });
        b.polyline(pts, Style().stroke(BLUE).width(3));
    }
    void dIcon(Canvas& b, int x, int y) {
        // 几个用基本图元拼出来的图标
        b.circle((float)(x + 70), (float)midY(y), 30.f, Style().fill(BLUE));
        b.polygon({{(float)(midX(x) - 15), (float)(midY(y) + 30)},
                   {(float)(midX(x) + 15), (float)(midY(y) + 30)},
                   {(float)midX(x), (float)(midY(y) - 30)}}, Style().fill(GREEN));
        b.rect((float)(x + 195), (float)(midY(y) - 28), 56.f, 56.f,
            Style().fill(AMBER).radius(12));
        b.line((float)(x + 205), (float)(midY(y) - 20), (float)(x + 241), (float)(midY(y) + 20),
            Style().stroke(0xFFFFFFFF).width(4));
    }
    void dMixedScene(Canvas& b, int x, int y) {
        checker(b, x + 26, midY(y) - 70, CW - 52, 140, 10);
        b.sector((float)(x + 90), (float)midY(y), 55.f, 0.f, 200.f, Style().fill(0xCC3B82F6));
        b.circle((float)(x + 180), (float)midY(y), 40.f, Style().fill(0xCC10B981));
        b.textCentered((float)(x + 90), (float)(midY(y) + 78), "半透明组合", 12, INK);
    }
    void dTextFitInCard(Canvas& b, int x, int y) {
        b.rect((float)(x + 26), (float)(midY(y) - 70), (float)(CW - 52), 140.f,
            Style().fill(0xFF0F172A).radius(12));
        b.textFitRect(x + 26, midY(y) - 70, CW - 52, 140,
            "深色卡片里的大段文字会自动缩放", 36, 0xFFFFFFFF);
    }
    void dAllShapes(Canvas& b, int x, int y) {
        // 一格里塞满各种图形，检查有没有画不出来的
        b.rect((float)(x + 26), (float)(midY(y) - 70), 60.f, 60.f, Style().fill(ROSE));
        b.circle((float)(x + 130), (float)(midY(y) - 40), 30.f, Style().fill(BLUE));
        b.ellipse((float)(x + 210), (float)(midY(y) - 40), 60.f, 40.f, Style().fill(GREEN));
        b.triangle((float)(x + 26), (float)(midY(y) + 60), (float)(x + 86), (float)(midY(y) + 60),
                   (float)(x + 56), (float)(midY(y) + 10), Style().fill(AMBER));
        b.sector((float)(x + 130), (float)(midY(y) + 30), 30.f, 0.f, 270.f, Style().fill(VIOLET));
        b.line((float)(x + 180), (float)(midY(y) + 15), (float)(x + 240), (float)(midY(y) + 60),
            Style().stroke(INK).width(4));
    }

    void dGauge(Canvas& b, int x, int y) {
        // 环形进度：底环 + 进度弧 + 中心挖白 + 文字
        b.sector((float)midX(x), (float)midY(y), 74.f, 0.f, 360.f, Style().fill(0xFFE2E8F0));
        b.sector((float)midX(x), (float)midY(y), 74.f, -90.f, -90.f + 360.f * 0.68f,
            Style().fill(BLUE));
        b.circle((float)midX(x), (float)midY(y), 50.f, Style().fill(CARD));
        b.textCentered((float)midX(x), (float)midY(y) - 6, "68%", 22, INK, FontStyle::Bold);
        b.textCentered((float)midX(x), (float)midY(y) + 22, "完成度", 11, DIM);
    }

    const Demo kPage7[] = {
        { "卡片",           "圆角 + 阴影 + 文字",   dCard },
        { "进度条",         "圆角矩形叠加",          dProgress },
        { "迷你图表",       "rect + polyline",       dMiniChart },
        { "图标组合",       "circle/三角形/圆角矩形", dIcon },
        { "半透明组合",     "sector + circle 叠加",  dMixedScene },
        { "深色卡片文字",   "textFitRect 自动缩放",  dTextFitInCard },
        { "全部图形一览",   "检查有没有画不出来的",   dAllShapes },
        { "环形进度条",     "两个 sector + 中心挖白",  dGauge },
    };

    const Page kPages[] = {
        { "基本图形",   "line / polyline / rect / circle / ellipse",        kPage1, 8 },
        { "多边形与曲线", "triangle / polygon / 旋转椭圆 / 闭合折线",        kPage2, 8 },
        { "扇形专题",   "sector 的各种角度写法与环形图",                     kPage3, 8 },
        { "图像变换",   "scaled / resized / rotated / cropped / draw*",     kPage4, 8 },
        { "混合模式",   "alpha / add / multiply / screen / overlay",        kPage5, 8 },
        { "文字",       "字号 / 居中 / 换行 / 自适应 / 样式 / 中英混排",      kPage6, 8 },
        { "综合示例",   "用基本图元拼出来的常见 UI 元素",                     kPage7, 8 },
    };
    const int PAGE_COUNT = sizeof(kPages) / sizeof(kPages[0]);

    // ======================= 绘制一页 =======================

    void renderPage(Canvas& board, int pageIdx) {
        const Page& pg = kPages[pageIdx];

        board.clear(BG);

        // 标题
        board.text(20, 14, "PA2D 功能展示板", 20, INK, FontStyle::Bold);
        board.text(20, 40, pg.title, 13, BLUE, FontStyle::Bold);
        board.text(150, 40, pg.sub, 12, DIM);

        // 页码
        char info[64];
        std::snprintf(info, sizeof(info), "第 %d / %d 页", pageIdx + 1, PAGE_COUNT);
        board.text(W - 150, 40, info, 13, DIM);

        // 格子
        for (int i = 0; i < pg.count && i < COLS * ROWS; ++i) {
            const int x = cellX(i), y = cellY(i);
            board.rect((float)x, (float)y, (float)CW, (float)CH,
                Style().fill(CARD).radius(8).stroke(EDGE));
            board.text(x + 12, y + 8, pg.demos[i].title, 13, INK, FontStyle::Bold);
            pg.demos[i].fn(board, x, y);
            board.text(x + 12, y + CH - 20, pg.demos[i].sig, 10, DIM);
        }

        // 底部翻页提示
        board.rect(0, (float)(H - FOOTER), (float)W, (float)FOOTER,
            Style().fill(0xFFE8EAED));
        board.text(20, H - 24, "← → 翻页     1 ~ 7 直达     Home / End 首末页", 12, DIM);

        // 页码圆点
        for (int i = 0; i < PAGE_COUNT; ++i) {
            const float cxDot = (float)(W - 150 + i * 18);
            board.circle(cxDot, (float)(H - 17), 5.f,
                Style().fill(i == pageIdx ? BLUE : Color(0xFFCBD5E1)));
        }
    }

} // namespace

int main() {
    Canvas board(W, H, BG);

    // 截图模式：不打开窗口，直接出图（可指定页）
    if (const char* out = std::getenv("PA2D_SNAPSHOT")) {
        int page = 0;
        if (const char* p = std::getenv("PA2D_PAGE")) {
            page = std::atoi(p) - 1;
            if (page < 0) page = 0;
            if (page >= PAGE_COUNT) page = PAGE_COUNT - 1;
        }
        renderPage(board, page);

        FILE* f = std::fopen(out, "wb");
        if (!f) { std::printf("写出失败: %s\n", out); return 1; }
        const Buffer& b = board.getBuffer();
        std::fprintf(f, "P6\n%d %d\n255\n", b.width, b.height);
        for (int y = 0; y < b.height; ++y)
            for (int x = 0; x < b.width; ++x) {
                const Color p = b.color[(size_t)y * b.width + x];
                std::fputc(p.r, f); std::fputc(p.g, f); std::fputc(p.b, f);
            }
        std::fclose(f);
        std::printf("已写出第 %d 页: %s\n", page + 1, out);
        return 0;
    }

    // 交互模式
    Loop loop(W, H, "PA2D 功能展示板");
    int page = 0;
    int drawn = -1;

    while (loop.next()) {
        const Input in = loop.input();

        if (in.keyPressed(0x27) || in.keyPressed(0x22)) {          // → / PageDown
            page = (page + 1) % PAGE_COUNT;
        }
        if (in.keyPressed(0x25) || in.keyPressed(0x21)) {          // ← / PageUp
            page = (page + PAGE_COUNT - 1) % PAGE_COUNT;
        }
        if (in.keyPressed(0x24)) page = 0;                         // Home
        if (in.keyPressed(0x23)) page = PAGE_COUNT - 1;            // End
        for (int i = 0; i < PAGE_COUNT; ++i) {                     // 1..7
            if (in.keyPressed(0x31 + i)) page = i;
        }

        if (page != drawn) {
            renderPage(board, page);
            drawn = page;
        }
        loop.present(board);
    }
    return 0;
}
