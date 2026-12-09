#include <pa2d.h>
using namespace pa2d;

int main() {
    Canvas canvas(640, 480);
    Loop loop(640, 480, "Hello PA2D");
    int frame = 0;
    while (loop.next()) {
        canvas.clear(0xFF0B0C10);
        canvas.circle(320, 240, 90, 0xFFFF6EE7_fill);
        canvas.text(24, 32, "PA2D Loop", 24, 0xFFE5E7EB, FontStyle::Bold);
        loop.present(canvas);
        if (++frame > 300) loop.close();
    }
    return 0;
}