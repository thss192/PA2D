// PA2D 最小示例：一个窗口、一块画布、一个圆。
// 同一份代码放到 Web 端就是页面画布（Loop 的语义两边一致）。
#include <pa2d.h>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);
    Loop loop(640, 480, "Hello PA2D");

    while (loop.next()) {
        canvas.clear(0xFF1E1E2E);
        canvas.circle(320, 240, 80, 0xFFA6E3A1_fill);
        canvas.textCentered(320, 360, "Hello PA2D", 28, 0xFFCDD6F4, FontStyle::Bold);
        loop.present(canvas);
    }
    return 0;
}