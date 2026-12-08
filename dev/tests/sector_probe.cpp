// ============================================================================
// sector 诊断台
//
// 把 sector 的各种角度输入逐一画出来，并统计实际覆盖的像素数，和理论值对照，
// 用来找出「0→360 画不出圆」之外还有哪些显示问题。
//
// 理论面积（半径 r=70，整圆约 15394 像素）：
//     90°  ≈ 3848      180° ≈ 7697      270° ≈ 11545
//     30°  ≈ 1283      45°  ≈ 1924
//
// 无窗口出图：set PA2D_SNAPSHOT=out.ppm  &&  sector_probe.exe
// ============================================================================
#include <pa2d.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

using namespace pa2d;

namespace {

    const int   W = 1120, H = 1110;
    const Color BG = Color(0xFFF3F4F6);
    const Color CARD = Color(0xFFFFFF);
    const Color EDGE = Color(0xFFE5E7EB);
    const Color INK = Color(0xFF111827);
    const Color DIM = Color(0xFF6B7280);
    const Color BAD = Color(0xFFDC2626);
    const Color OKC = Color(0xFF059669);
    const Color FILL = Color(0xFF3B82F6);

    const float R = 70.0f;
    const double FULL_AREA = 3.14159265 * R * R;

    // 统计非背景像素
    long countFilled(const Canvas& c) {
        const Buffer& b = c.getBuffer();
        long n = 0;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) {
            const Color p = b.color[i];
            if (p.r != 255 || p.g != 255 || p.b != 255) ++n;
        }
        return n;
    }

    // 一个用例：标题 + 形状 + 实测/理论对比
    struct Case {
        const char* label;
        float start;
        float end;
        double expectFrac;   // 期望占整圆的比例（1.0 = 整圆）
        const char* expectText;
    };

    void drawCase(Canvas& board, int x, int y, int w, int h, const Case& cs) {
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));

        board.text(x + 12, y + 10, cs.label, 13, INK);

        // 每个用例单独画在小画布上，便于精确统计
        const int size = (int)(R * 2) + 8;
        Canvas cell(size, size, 0xFFFFFFFF);
        cell.sector(R + 4.0f, R + 4.0f, R, cs.start, cs.end, Style().fill(FILL));

        const long got = countFilled(cell);
        const long want = (long)(FULL_AREA * cs.expectFrac + 0.5);

        // 贴到卡片里
        board.blit(cell, x + (w - size) / 2, y + 34);

        // 结果对比：偏差超过 15% 判为异常
        const bool bad = (want > 0 && std::abs(got - want) > want * 0.15) ||
                         (want == 0 && got > 10);
        char line[160];
        std::snprintf(line, sizeof(line), "实测 %ld / 期望 %ld", got, want);
        std::printf("  %-22s 实测 %-7ld 期望 %-7ld  %s", cs.label, got, want, bad ? "异常" : "ok");
        std::printf("\n");
        board.text(x + 12, y + h - 42, line, 13, bad ? BAD : OKC);

        board.text(x + 12, y + h - 22, cs.expectText, 12, DIM);
    }

} // namespace

int main() {
    Canvas board(W, H, BG);

    board.text(24, 20, "sector 诊断台", 22, INK, FontStyle::Bold);
    board.text(24, 50, "半径 70，整圆理论面积约 15394 像素；每格下方是实测值与期望值", 14, DIM);

    const Case cases[] = {
        { "sector(0, 360)",   0.0f,  360.0f, 1.0,   "整圆" },
        { "sector(90, 450)",  90.0f, 450.0f, 1.0,   "整圆（跨一整圈）" },
        { "sector(0, 540)",   0.0f,  540.0f, 1.0,   "整圆（超一圈）" },
        { "sector(0, 0)",     0.0f,  0.0f,   0.0,   "零跨度，应什么都不画" },

        { "sector(0, 90)",    0.0f,  90.0f,  0.25,  "四分之一" },
        { "sector(0, 720)",    0.0f,  720.0f, 1.0,  "整圆（两圈）" },
        { "sector(-90, 90)",  -90.0f, 90.0f,  0.5,  "半圆，负角起步" },
        { "sector(270, 360)", 270.0f, 360.0f, 0.25, "四分之一" },

        { "sector(-45, 45)",  -45.0f, 45.0f, 0.25,  "跨 0°，四分之一" },
        { "sector(350, 20)",  350.0f, 20.0f, 30.0 / 360.0, "首尾倒置，应环绕 30°" },
        { "sector(315, 45)",  315.0f, 45.0f, 0.25,  "首尾倒置，跨 0° 的 90°" },
        { "sector(0, 30)",    0.0f,  30.0f,  30.0 / 360.0, "30° 窄扇形" },
    };

    const int cols = 4, cellW = 262, cellH = 232;
    const int x0 = 26, y0 = 86;
    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); ++i) {
        const int cx = x0 + (i % cols) * (cellW + 14);
        const int cy = y0 + (i / cols) * (cellH + 14);
        drawCase(board, cx, cy, cellW, cellH, cases[i]);
    }

    // ---------------- 拼块测试：8 个 45° 扇形应正好铺满整圆 ----------------
    {
        const int x = 26, y = y0 + 3 * (cellH + 14), w = 540, h = 250;
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 14, y + 10, "拼块测试：8 个 45° 扇形铺满整圆", 14, INK);
        board.text(x + 14, y + 34, "相邻扇形之间若有缝隙或重叠，说明角度边界算错", 12, DIM);

        const float cx = x + 110.0f, cy = y + 130.0f;
        const Color palette[] = { 0xFF3B82F6, 0xFF60A5FA, 0xFF10B981, 0xFF34D399,
                                  0xFFF59E0B, 0xFFFBBF24, 0xFFEF4444, 0xFFF87171 };
        for (int i = 0; i < 8; ++i) {
            board.sector(cx, cy, 78.0f, i * 45.0f, (i + 1) * 45.0f, Style().fill(palette[i]));
        }

        const int size = 160;
        Canvas one(size, size, 0xFFFFFFFF);
        for (int i = 0; i < 8; ++i) {
            one.sector(size / 2.0f, size / 2.0f, 78.0f, i * 45.0f, (i + 1) * 45.0f, Style().fill(palette[i]));
        }
        const long got = countFilled(one);
        const long want = (long)(3.14159265 * 78 * 78 + 0.5);
        char line[160];
        std::snprintf(line, sizeof(line), "8 块合计 %ld / 整圆 %ld", got, want);
        board.text(x + 230, y + 190, line, 14, (got < want * 0.9) ? BAD : OKC);

        // 放大看一块的角边界
        board.text(x + 230, y + 214, "若拼不满，多为角度边界 AA 或首尾环绕处理有误", 12, DIM);
    }

    // ---------------- 半径一致性：扇形 vs 圆 vs 矩形 ----------------
    {
        const int x = 580, y = y0 + 3 * (cellH + 14), w = 514, h = 250;
        board.rect((float)x, (float)y, (float)w, (float)h,
            Style().fill(CARD).radius(10).stroke(EDGE));
        board.text(x + 14, y + 10, "半径一致性：同一半径，圆 / 矩形 / 扇形应一样大", 14, INK);
        board.text(x + 14, y + 34, "沿 +x 找覆盖率跨过 50% 的位置，并在相邻像素间做插值（亚像素精度）", 12, DIM);

        // 覆盖率 = (255 - r) / 255；返回 50% 穿越点距中心的距离（像素中心 +0.5）
        auto half50 = [](const Canvas& c, int cx, int cy) -> float {
            const Buffer& b = c.getBuffer();
            float prevD = -1.0f, prevC = 1.0f;
            for (int d = 1; d < b.width; ++d) {
                const int px = cx + d;
                if (px >= b.width) break;
                // 按实际填充色归一化：满覆盖 = 填充色的 R 通道（不是 255）
                const float full = (float)(255 - 0x11);
                const float cov = (255 - b.color[(size_t)cy * b.width + px].r) / full;
                if (cov < 0.5f) {
                    if (prevD < 0.0f) return (float)d + 0.5f;
                    const float t = (prevC - 0.5f) / (prevC - cov);
                    return prevD + t * ((float)d - prevD) + 0.5f;
                }
                prevD = (float)d; prevC = cov;
            }
            return prevD + 0.5f;
        };

        const int S = 64;
        const float R = 24.0f;
        Canvas cCircle(S, S, 0xFFFFFFFF); cCircle.circle(S*0.5f, S*0.5f, R, Style().fill(0xFF111827));
        Canvas cRect(S, S, 0xFFFFFFFF);   cRect.rect(S*0.5f-R, S*0.5f-R, R*2, R*2, Style().fill(0xFF111827));
        Canvas cSector(S, S, 0xFFFFFFFF); cSector.sector(S*0.5f, S*0.5f, R, 0.0f, 360.0f, Style().fill(0xFF111827));

        const float rc = half50(cCircle, S/2, S/2);
        const float rr = half50(cRect,   S/2, S/2);
        const float rs = half50(cSector, S/2, S/2);

        board.drawScaled(cCircle, x + 110.0f, y + 120.0f, 2.4f);
        board.drawScaled(cRect,   x + 260.0f, y + 120.0f, 2.4f);
        board.drawScaled(cSector, x + 410.0f, y + 120.0f, 2.4f);

        char l1[96];
        const bool bad = std::abs(rs - rc) > 0.4f;
        std::snprintf(l1, sizeof(l1), "circle %.2f   rect %.2f   sector %.2f   （半径 %.0f）", rc, rr, rs, R);
        board.text(x + 14, y + 196, l1, 13, bad ? BAD : OKC);
        board.text(x + 14, y + 226, bad
            ? "扇形比圆大：它的抗锯齿过渡带跑到了形状外侧"
            : "扇形与圆一致：过渡带都位于形状内侧", 12, DIM);

        std::printf("  半径一致性  circle=%.2f  rect=%.2f  sector=%.2f  %s\n",
                    rc, rr, rs, bad ? "sector 偏大" : "ok");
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

    Loop loop(W, H, "PA2D sector 诊断台");
    while (loop.next()) loop.present(board);
    return 0;
}
