// 分层基准：把一帧拆成「光栅 / 通道转换 / 帧搬运」三段分别计时，
// 用来判断 Web 端到底慢在哪一段，而不是只测光栅。
//
// 构建：powershell -File web\wasm\build.ps1 -Test bench_split
// wasm 侧用构造期自动运行（build.ps1 带 -sINVOKE_RUN=0，main 不会被调用）。
#include <pa2d.h>
#include "frame_convert.h"   // 靠 -I pa2d/src/platform/web 解析
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

using namespace pa2d;
using Clock = std::chrono::high_resolution_clock;

static const int W = 800, H = 600, FRAMES = 60;

static double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// 与 bench.cpp 相同的合成场景：24 圆 + 12 圆角矩形 + 三角 + 贴图混合
static void drawScene(Canvas& canvas, const Canvas& sprite) {
    canvas.clear(0xFF0B0C10);
    Style s = 0x8034C759_fill + 3_w;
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

static volatile unsigned g_sink = 0;

// [dsh] 正确性自检：SIMD 版必须和标量参考实现逐字节一致。
static bool checkConvert() {
    const std::size_t N = 1023;   // 故意不是 16 的倍数，覆盖尾部标量分支
    std::vector<uint32_t> src(N);
    uint32_t s = 12345u;
    for (std::size_t i = 0; i < N; ++i) { s = s * 1664525u + 1013904223u; src[i] = s; }

    std::vector<uint8_t> fast(N * 4), slow(N * 4);
    pa2d::web::bgraToRgba(src.data(), fast.data(), N);
    for (std::size_t i = 0; i < N; ++i) {
        const uint32_t v = src[i];
#ifdef PA2D_PIXEL_RGBA
        // 画布内存序就是 RGBA，转换退化为直通
        std::memcpy(&slow[i * 4], &v, 4);
#else
        slow[i * 4 + 0] = (uint8_t)(v >> 16);
        slow[i * 4 + 1] = (uint8_t)(v >> 8);
        slow[i * 4 + 2] = (uint8_t)(v);
        slow[i * 4 + 3] = (uint8_t)(v >> 24);
#endif
    }
    return std::memcmp(fast.data(), slow.data(), N * 4) == 0;
}

static void runAll() {
    printf("[selfcheck] bgraToRgba SIMD == scalar : %s\n", checkConvert() ? "PASS" : "FAIL");
    Canvas canvas(W, H, 0xFF0B0C10);
    Canvas sprite(160, 160, 0x00000000);
    for (int i = 0; i < 6; ++i)
        sprite.circle(30 + i * 18, 40 + (i % 3) * 30, 12 + i * 2, 0x88FF3B30_fill + 2_w);

    // ---- 1) 纯光栅 ----
    auto t0 = Clock::now();
    for (int f = 0; f < FRAMES; ++f) drawScene(canvas, sprite);
    const double raster = msSince(t0) / FRAMES;

    // ---- 2) 通道转换（上屏前把画布格式转成 ImageData 要的 RGBA）----
    std::vector<uint8_t> rgba((size_t)W * H * 4);
    const Buffer& buf = canvas.getBuffer();
    t0 = Clock::now();
    for (int f = 0; f < FRAMES; ++f) {
        // [dsh] 这里改为调用与真实渲染路径共用的实现（frame_convert.h），
        // 保证基准量和运行时跑的是同一份代码。
        pa2d::web::bgraToRgba(reinterpret_cast<const uint32_t*>(buf.color),
                              rgba.data(), (size_t)(W * H));
        g_sink += rgba[f & 1023];
    }
    const double convert = msSince(t0) / FRAMES;

    // ---- 3) 帧搬运（Window::render 做的事：整帧填充 + 逐像素拷贝）----
    Buffer dst(W, H, Color(0xFF0B0C10));
    t0 = Clock::now();
    for (int f = 0; f < FRAMES; ++f) {
        std::fill(dst.color, dst.color + (size_t)W * H, Color(0xFF0B0C10));
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                dst.color[(size_t)y * W + x] = buf.color[(size_t)y * W + x];
            }
        }
        g_sink += dst.color[f].data;
    }
    const double copy = msSince(t0) / FRAMES;

    // ---- 4) 若把上面两步换成一次 memcpy（同尺寸、同格式时的理论上限）----
    t0 = Clock::now();
    for (int f = 0; f < FRAMES; ++f) {
        std::memcpy(dst.color, buf.color, (size_t)W * H * sizeof(Color));
        g_sink += dst.color[f].data;
    }
    const double memcpyMs = msSince(t0) / FRAMES;

    printf("[frame] %dx%d  raster %.2f ms | convert %.2f ms | fill+copy %.2f ms | memcpy %.2f ms\n",
           W, H, raster, convert, copy, memcpyMs);
    printf("[total] raster+convert+copy = %.2f ms  =>  %.0f fps\n",
           raster + convert + copy, 1000.0 / (raster + convert + copy));
    printf("[ideal] raster+memcpy       = %.2f ms  =>  %.0f fps\n",
           raster + memcpyMs, 1000.0 / (raster + memcpyMs));
    printf("[sink] %u\n", (unsigned)g_sink);
}

#ifdef __EMSCRIPTEN__
// build.ps1 用 -sINVOKE_RUN=0，main 不会被调用；用构造期自动跑。
struct AutoRun { AutoRun() { runAll(); } };
static AutoRun g_autoRun;
int main() { return 0; }
#else
int main() { runAll(); return 0; }
#endif