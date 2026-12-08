// ============================================================================
// 混合与采样诊断台（A 组问题）
//
// 每个用例都同时给出「期望值」和「实测值」，便于判断偏差有多大：
//
//   A1  半透明色合成到「透明」画布上 —— RGB 是否被拉暗
//   A2  缩放带透明边缘的图 —— 边缘是否发白（白色越界采样）
//   A3  opacity = 255 的不透明度归一化 —— 是否只能到 254
//   A5  全透明图像旋转 90° —— 是否冒出 alpha=1 的杂点
//   A7  放大时左边缘 —— SIMD 与标量尾判据不同导致的丢边
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  blend_probe.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>

using namespace pa2d;

namespace {

    const int   W = 1000, H = 760;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color OKC = Color(0xFF059669);

    void card(Canvas& b, int x, int y, int w, int h, const char* t, const char* s) {
        b.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        b.text(x + 14, y + 12, t, 16, INK, FontStyle::Bold);
        if (s) b.text(x + 14, y + 36, s, 12, DIM);
    }

    // 把一个小画布放大贴出去，并给它一个棋盘格底以便看清 alpha
    void drawChecker(Canvas& b, int x, int y, int w, int h, int cell = 8) {
        for (int j = 0; j * cell < h; ++j)
            for (int i = 0; i * cell < w; ++i) {
                const bool dark = ((i + j) & 1) != 0;
                b.rect((float)(x + i * cell), (float)(y + j * cell),
                    (float)cell, (float)cell,
                    Style().fill(dark ? 0xFFD1D5DB : 0xFFFFFFFF));
            }
    }

    void line(Canvas& b, int x, int y, const char* s, const Color& c) {
        b.text(x, y, s, 12, c);
    }

} // namespace

int main() {
    Canvas board(W, H, BG);
    board.text(24, 18, "混合与采样诊断台（A 组）", 22, INK, FontStyle::Bold);
    board.text(24, 48, "每个用例都给出期望值与实测值；背景棋盘格用于看清 alpha", 13, DIM);

    // ================= A1：半透明色合成到透明画布 =================
    {
        const int X = 20, Y = 80, CW = 470, CH = 320;
        card(board, X, Y, CW, CH, "A1  半透明合成到透明画布",
            "src = 50% 红，dst = 完全透明；期望合成后仍是纯红 + 50% alpha");

        // 实测：库的结果
        Canvas dst(60, 60, 0x00000000);        // 显式全透明（默认是白底！）
        Canvas src(60, 60, 0x80FF0000);         // 50% 红
        dst.alphaBlend(src, 0, 0, 255);
        const Color got = dst.getBuffer().color[30 * 60 + 30];

        // 期望：手算（正确 source-over）
        const Color want(0x80, 255, 0, 0);

        drawChecker(board, X + 30, Y + 70, 120, 120);
        board.blit(dst, X + 30, Y + 70);

        // 对照：直接铺一个正确颜色的方块
        board.rect((float)(X + 200), (float)(Y + 70), 120.f, 120.f, Style().fill(0x80FF0000));

        char l1[160];
        std::snprintf(l1, sizeof(l1), "实测 RGBA = (%d,%d,%d,%d)", got.r, got.g, got.b, got.a);
        std::snprintf(l1, sizeof(l1), "实测 (%3d,%3d,%3d,%3d)   期望 (%3d,%3d,%3d,%3d)",
                      got.r, got.g, got.b, got.a, want.r, want.g, want.b, want.a);
        const bool bad = std::abs((int)got.r - 255) > 8;
        board.text(X + 14, Y + CH - 60, l1, 13, bad ? BAD : OKC);
        line(board, X + 30, Y + 200, "库的合成结果", DIM);
        line(board, X + 200, Y + 200, "正确颜色（对照）", DIM);
        board.text(X + 14, Y + CH - 32, bad
            ? "偏差来源：RGB 用直通 lerp，没有除以合成后的 alpha，朝透明黑塌陷"
            : "RGB 已按 source-over 正确加权", 12, bad ? BAD : OKC);

        std::printf("A1 半透明合成到透明底: 实测(%d,%d,%d,%d) 期望(255,0,0,128) %s\n",
                    got.r, got.g, got.b, got.a, bad ? "偏暗" : "ok");
    }

    // ================= A2：缩放带透明边缘的图 =================
    {
        const int X = 20, Y = 416, CW = 470, CH = 320;
        card(board, X, Y, CW, CH, "A2  缩放带透明边缘的图",
            "边缘半透明像素的 RGB 应保持纯红；会被白色越界采样拉亮");

        // 源：8x8 透明底，中间 4x4 纯红
        Canvas src(8, 8, 0x00000000);
        src.rect(2, 2, 4, 4, Style().fill(0xFFFF0000));

        Canvas big = src.scaled(6.0f);

        drawChecker(board, X + 30, Y + 70, 192, 192);
        board.blit(big, X + 30, Y + 70);

        // 在放大图里找一个 alpha 介于 0 和 255 之间的边缘像素，看它的 RGB
        const Buffer& b = big.getBuffer();
        int foundR = -1, foundA = -1;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) {
            const Color p = b.color[i];
            if (p.a > 8 && p.a < 248) { foundR = p.r; foundA = p.a; break; }
        }
        char l2[200];
        std::snprintf(l2, sizeof(l2), "半透明边缘像素: R=%d  (a=%d)  期望 R=255",
                      foundR, foundA);
        const bool bad = (foundR >= 0) && (foundR < 240);
        board.text(X + 14, Y + CH - 60, l2, 13, bad ? BAD : OKC);
        board.text(X + 14, Y + CH - 32, bad
            ? "偏差来源：四通道各自独立插值，透明像素的白色 RGB 被算进了红里"
            : "边缘颜色正确", 12, bad ? BAD : OKC);

        std::printf("A2 缩放半透明边缘: 首个半透明像素 R=%d (a=%d)，期望 255 %s\n",
                    foundR, foundA, bad ? "被拉亮" : "ok");
    }

    // ================= A3：opacity 归一化 =================
    {
        const int X = 520, Y = 80, CW = 460, CH = 150;
        card(board, X, Y, CW, CH, "A3  opacity = 255 的不透明度",
            "把不透明的白画到黑上，opacity=255 应当得到纯白 255");

        Canvas dst(20, 20, 0xFF000000);      // 黑底
        Canvas src(20, 20, 0xFFFFFFFF);      // 不透明白
        dst.alphaBlend(src, 0, 0, 255);
        const int got = dst.getBuffer().color[10 * 20 + 10].r;

        char l3[160];
        std::snprintf(l3, sizeof(l3), "实测灰度 = %d   期望 255", got);
        const bool bad = (got != 255);
        board.text(X + 14, Y + 76, l3, 14, bad ? BAD : OKC);
        board.text(X + 14, Y + 104, bad
            ? "偏差来源：归一化用 >>8（除以 256），255*255/256 = 254"
            : "归一化正确", 12, bad ? BAD : OKC);

        std::printf("A3 opacity=255: 实测 %d 期望 255 %s\n", got, bad ? "差 1" : "ok");
    }

    // ================= A5：全透明图旋转 90° =================
    {
        const int X = 520, Y = 246, CW = 460, CH = 224;
        card(board, X, Y, CW, CH, "A5  全透明图旋转 90°",
            "源像素是 (0,0,0,0)；旋转后不应冒出任何 alpha");

        Canvas src(8, 8, 0x00000000);         // 显式全透明
        Canvas rot = src.rotated(90.0f);

        const Buffer& b = rot.getBuffer();
        int maxA = 0, maxR = 0, nonZero = 0;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) {
            const Color p = b.color[i];
            if (p.a > maxA) maxA = p.a;
            if (p.r > maxR) maxR = p.r;
            if (p.a != 0 || p.r != 0 || p.g != 0 || p.b != 0) ++nonZero;
        }

        drawChecker(board, X + 30, Y + 70, 128, 128);
        board.blit(rot, X + 30, Y + 70);
        board.rect((float)(X + 30), (float)(Y + 70), 128.f, 128.f,
            Style().stroke(0xFF9CA3AF).width(1));

        char l5[200];
        std::snprintf(l5, sizeof(l5), "最大 alpha = %d   最大 R = %d   非零像素 = %d",
                      maxA, maxR, nonZero);
        const bool bad = (maxA != 0) || (maxR != 0);
        board.text(X + 180, Y + 110, l5, 13, bad ? BAD : OKC);
        board.text(X + 180, Y + 140, bad
            ? "偏差来源：输出通道被 clamp 到 [1,255]，0 变成了 1"
            : "全透明保持全零", 12, bad ? BAD : OKC);

        std::printf("A5 透明图旋转 90°: maxA=%d maxR=%d 非零像素=%d %s\n",
                    maxA, maxR, nonZero, bad ? "有杂点" : "ok");
    }

    // ================= A7：放大时的左边缘 =================
    {
        const int X = 520, Y = 486, CW = 460, CH = 250;
        card(board, X, Y, CW, CH, "A7  放大时左边缘是否缺一列",
            "源图左侧不透明，放大后第一列不应消失");

        auto firstCoveredColumn = [](const Canvas& c) -> int {
            const Buffer& b = c.getBuffer();
            for (int x = 0; x < b.width; ++x)
                for (int y = 0; y < b.height; ++y)
                    if (b.color[(size_t)y * b.width + x].a > 0) return x;
            return -1;
        };

        Canvas src(16, 16, 0xFFFF0000);       // 全不透明
        Canvas big = src.scaled(4.0f);
        const int col = firstCoveredColumn(big);

        drawChecker(board, X + 30, Y + 70, 192, 192);
        board.blit(big, X + 30, Y + 70);
        board.rect((float)(X + 30), (float)(Y + 70), 192.f, 192.f,
            Style().stroke(0xFF9CA3AF).width(1));

        char l7[200];
        std::snprintf(l7, sizeof(l7), "首个被覆盖的列 = %d   期望 0", col);
        const bool bad = (col != 0);
        board.text(X + 240, Y + 120, l7, 13, bad ? BAD : OKC);
        board.text(X + 240, Y + 150, bad
            ? "偏差来源：SIMD 要求采样坐标 >= 1.0，标量尾却允许 >= 0，两者窗口不同"
            : "左右边缘完整", 12, bad ? BAD : OKC);

        std::printf("A7 放大 4 倍左边缘: 首个覆盖列=%d 期望 0 %s\n",
                    col, bad ? "缺边" : "ok");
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

    Loop loop(W, H, "PA2D 混合与采样诊断台");
    while (loop.next()) loop.present(board);
    return 0;
}