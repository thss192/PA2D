// Throughput probe: a representative frame, repeated, timed in both builds.
#include <pa2d.h>
#include <chrono>
#include <cstdio>

using namespace pa2d;
using Clock = std::chrono::high_resolution_clock;

int main() {
    const int W = 800, H = 600, FRAMES = 60;
    Canvas canvas(W, H, 0xFF0B0C10);
    Canvas sprite(160, 160, 0x00000000);
    for (int i = 0; i < 6; ++i)
        sprite.circle(30 + i * 18, 40 + (i % 3) * 30, 12 + i * 2, 0x88FF3B30_fill + 2_w);

    Style s = 0x8034C759_fill + 3_w;

    auto t0 = Clock::now();
    for (int f = 0; f < FRAMES; ++f) {
        canvas.clear(0xFF0B0C10);
        for (int i = 0; i < 24; ++i)
            canvas.circle(80 + (i * 53) % (W - 160), 80 + (i * 97) % (H - 160), 24 + (i % 5) * 6, s);
        for (int i = 0; i < 12; ++i) {
            Style rs = 0x660A84FF_fill + 2_w;
            rs.radius((float)(i * 3));
            canvas.rect(40 + i * 55, 420, 48, 90, rs);
        }
        canvas.triangle(200, 120, 380, 90, 300, 260, 0x77FFD60A_fill + 2_w);
        canvas.alphaBlend(sprite, 500, 180, 160);
    }
    auto t1 = Clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    printf("%.2f ms/frame (%d frames)\n", ms / FRAMES, FRAMES);
    return 0;
}
