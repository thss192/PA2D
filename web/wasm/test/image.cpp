// Image pipeline example: decode a PNG in the browser, draw it with PA2D.
#include <pa2d.h>
#include <cmath>

using namespace pa2d;

int main() {
    Window win(800, 600, "Images");
    Canvas canvas(800, 600, 0xFF0B0C10);

    Canvas logo;
    bool ok = logo.loadImage("prism.png", 220, 220);

    win.show();
    for (int frame = 0; !win.isClosed(); ++frame) {
        canvas.clear(0xFF0B0C10);
        float t = frame * 0.02f;

        canvas.text(32, 24, "loadImage()", 28, 0xFFF3F4F6, FontStyle::Bold);
        canvas.text(32, 64, "浏览器解码 PNG → PA2D Buffer → 旋转/缩放/混合", 15, 0xFF9CA3AF);

        if (ok) {
            canvas.drawRotated(logo, 400, 330, t * 20.0f);
            canvas.drawScaled(logo, 170, 330, 0.45f);
            canvas.alphaBlend(logo, 620, 240, 110);
            canvas.text(96, 470, "drawRotated", 14, 0xFF6B7280);
            canvas.text(120, 490, "drawScaled", 14, 0xFF6B7280);
            canvas.text(600, 490, "alphaBlend", 14, 0xFF6B7280);
        } else {
            canvas.text(32, 120, "loadImage failed — 检查 assets 预加载", 18, 0xFFFF6060);
        }
        win.render(canvas);
    }
    return 0;
}