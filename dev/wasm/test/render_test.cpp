// Headless raster smoke test: exercises the real PA2D draw core inside wasm.
// Draws a handful of shapes and writes a PPM so we can eyeball the output.
#include <pa2d.h>
#include <cstdio>

using namespace pa2d;

int main() {
    const int W = 640, H = 480;
    Buffer buf(W, H, White);

    // Rounded rect with fill + stroke
    roundRect(buf, 40, 40, 200, 120, 0xFFFF3B30, 0xFF1C1C1E, 18.0f, 4.0f);
    // Circle
    circle(buf, 380, 160, 90, 0xFF34C759, 0xFF0B0C10, 3.0f);
    // Triangle
    triangle(buf, 80, 420, 220, 420, 150, 280, 0xFF0A84FF, 0xFF0B0C10, 2.0f);
    // Line + ellipse + sector
    line(buf, 0, 0, W, H, 0x66FFD60A, 2.0f);
    ellipse(buf, 480, 360, 220, 120, 0.4f, 0x88AF52DE, 0xFF0B0C10, 2.0f);
    sector(buf, 320, 240, 60, 30.0f, 200.0f, 0xCCFF9F0A, 0xFF0B0C10, 2.0f, true, true);

    FILE* f = fopen("out.ppm", "wb");
    if (!f) { printf("cannot open out.ppm\n"); return 1; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; ++i) {
        const Color& c = buf.color[i];
        unsigned char rgb[3] = { c.r, c.g, c.b };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("rendered %dx%d\n", W, H);
    return 0;
}