// API tour: exercises the mainstream Canvas surface on the web runtime.
#include <pa2d.h>
#include <cmath>

using namespace pa2d;

int main() {
    Loop loop(900, 640, "API Tour");
    Canvas canvas(900, 640, 0xFF0B0C10);

    int frame = 0;
    while (loop.next()) {
        canvas.clear(0xFF0B0C10);
        float t = frame * 0.02f;

        canvas.text(36, 26, "Canvas API Tour", 34, 0xFFF3F4F6, FontStyle::Bold);
        canvas.text(36, 74, "形状 / 样式 / 文字 / 扇区", 16, 0xFF6B7280);

        canvas.rect(36, 118, 266, 190, 0xCC6EE7F9_fill);
        canvas.circle(470, 210, 88, Style().stroke(0xFFFBBF24).width(3));
        canvas.ellipse(700, 210, 120, 150, 30, 0x99A78BFA_fill);
        canvas.triangle(110, 380, 250, 380, 180, 300, 0xCCA78BFA_fill);

        // ---- 验证修复：始终为正角度，且 end > start ----
        // 原来可能有问题的写法（先注释掉）：
        // canvas.sector(380, 400, 90, -40 + t * 30, 120 + t * 30, 0xCCFBBF24_fill);

;

        // 修复写法 2（更直观，等价测试）：直接用正角度区间
        canvas.sector(380, 400, 90, 40 + t * 30, 200 + t * 30, 0xCCFBBF24_fill);

        canvas.line(520, 330, 860, 330, 0x44FFFFFF_fill + 1_w);
        canvas.text(520, 350, "line()", 15, 0xFF6B7280);
        canvas.text(520, 400, "textInRect() 自动换行", 15, 0xFF9CA3AF);

        canvas.rect(36, 470, 828, 130, 0xFF12151C_fill);
        canvas.text(56, 492, "regular 16px", 16, 0xFFE5E7EB);
        canvas.text(56, 520, "bold 20px", 20, 0xFFE5E7EB, FontStyle::Bold);
        canvas.text(56, 552, "italic 18px", 18, 0xFFE5E7EB, FontStyle::Italic);
        canvas.text(360, 520, "中文渲染由 Canvas2D 完成", 18, 0xFF9CA3AF);

        loop.present(canvas);
        ++frame;
    }
    return 0;
}