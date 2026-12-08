// ============================================================================
// 渲染性能基准
//
// 对每个图元渲染若干次，报告总耗时与每秒像素数。用来判断优化是否有效，
// 以及时间到底花在哪个图元上。
//
// 用法：bench_render [重复次数]（默认 200）
// ============================================================================
#include <pa2d.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace pa2d;

namespace {

    const int SIZE = 512;
    using Clock = std::chrono::steady_clock;

    struct Result {
        std::string name;
        double ms = 0.0;
        long long pixels = 0;   // 覆盖的像素数（每次）
    };

    std::vector<Result> results;

    // 跑 fn 若干次并记录
    void bench(const char* name, int iters, void (*fn)(Canvas&, int)) {
        Canvas canvas(SIZE, SIZE, 0xFFFFFFFF);

        // 预热一次，避免首次的缓存/页错误计入
        fn(canvas, 0);

        const auto t0 = Clock::now();
        for (int i = 0; i < iters; ++i) {
            canvas.clear(0xFFFFFFFF);
            fn(canvas, i);
        }
        const auto t1 = Clock::now();

        const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

        // 统计一帧覆盖了多少像素，用于换算每秒像素
        canvas.clear(0xFFFFFFFF);
        fn(canvas, 0);
        const Buffer& b = canvas.getBuffer();
        long long px = 0;
        for (size_t i = 0; i < (size_t)b.width * b.height; ++i) {
            const Color p = b.color[i];
            if (p.r != 255 || p.g != 255 || p.b != 255) ++px;
        }

        results.push_back({ name, ms, px });
    }

    // ---------------- 各图元 ----------------
    void bCircle(Canvas& c, int) {
        c.circle(SIZE * 0.5f, SIZE * 0.5f, 200.0f, Style().fill(0xFF000000));
    }
    void bCircleStroke(Canvas& c, int) {
        c.circle(SIZE * 0.5f, SIZE * 0.5f, 200.0f, Style().stroke(0xFF000000).width(4));
    }
    void bEllipse(Canvas& c, int) {
        c.ellipse(SIZE * 0.5f, SIZE * 0.5f, 400.0f, 250.0f, Style().fill(0xFF000000));
    }
    void bRect(Canvas& c, int) {
        c.rect(20, 20, 470, 470, Style().fill(0xFF000000));
    }
    void bSectorFull(Canvas& c, int) {
        c.sector(SIZE * 0.5f, SIZE * 0.5f, 200.0f, 0.0f, 360.0f, Style().fill(0xFF000000));
    }
    void bSectorQuarter(Canvas& c, int) {
        c.sector(SIZE * 0.5f, SIZE * 0.5f, 200.0f, 0.0f, 90.0f, Style().fill(0xFF000000));
    }
    void bSectorStroke(Canvas& c, int) {
        c.sector(SIZE * 0.5f, SIZE * 0.5f, 200.0f, 0.0f, 270.0f, Style().stroke(0xFF000000).width(3));
    }
    void bTriangle(Canvas& c, int) {
        c.triangle(20, 480, 490, 480, 255, 30, Style().fill(0xFF000000));
    }
    void bPolygonSmall(Canvas& c, int) {
        std::vector<Point> v;
        for (int i = 0; i < 6; ++i) {
            const float a = -1.5708f + i * 1.0472f;
            v.push_back({ SIZE * 0.5f + 200 * std::cos(a), SIZE * 0.5f + 200 * std::sin(a) });
        }
        c.polygon(v, Style().fill(0xFF000000));
    }
    void bPolygonMany(Canvas& c, int) {
        std::vector<Point> v;
        for (int i = 0; i < 64; ++i) {
            const float a = i * 6.28318f / 64;
            const float r = (i & 1) ? 120.0f : 220.0f;
            v.push_back({ SIZE * 0.5f + r * std::cos(a), SIZE * 0.5f + r * std::sin(a) });
        }
        c.polygon(v, Style().fill(0xFF000000));
    }
    void bPolylineFew(Canvas& c, int) {
        c.polyline({ {20, 100}, {250, 400}, {480, 100} }, Style().stroke(0xFF000000).width(4));
    }
    void bPolylineMany(Canvas& c, int) {
        std::vector<Point> v;
        for (int i = 0; i < 128; ++i) {
            const float t = i / 127.0f;
            v.push_back({ 20 + t * 470, SIZE * 0.5f + 180 * std::sin(t * 25.0f) });
        }
        c.polyline(v, Style().stroke(0xFF000000).width(4));
    }
    void bLine(Canvas& c, int) {
        c.line(20, 100, 480, 400, Style().stroke(0xFF000000).width(4));
    }

    // 典型场景：一帧里画很多小图形
    void bManyShapes(Canvas& c, int i) {
        const int n = 200;
        for (int k = 0; k < n; ++k) {
            const float x = 20 + (k % 20) * 24.0f;
            const float y = 20 + (k / 20) * 48.0f;
            c.circle(x, y, 10.0f, Style().fill(0xFF3B82F6));
        }
    }

} // namespace

int main(int argc, char** argv) {
    const int iters = (argc > 1) ? std::max(1, std::atoi(argv[1])) : 200;

    bench("circle r=200 填充",      iters, bCircle);
    bench("circle r=200 描边",      iters, bCircleStroke);
    bench("ellipse 400x250 填充",   iters, bEllipse);
    bench("rect 470x470 填充",      iters, bRect);
    bench("sector 360° 填充",       iters, bSectorFull);
    bench("sector 90° 填充",        iters, bSectorQuarter);
    bench("sector 270° 描边",       iters, bSectorStroke);
    bench("triangle 填充",          iters, bTriangle);
    bench("polygon 6 顶点",         iters, bPolygonSmall);
    bench("polygon 64 顶点",        iters, bPolygonMany);
    bench("line 一条",              iters, bLine);
    bench("polyline 3 段",          iters, bPolylineFew);
    bench("polyline 128 段",        iters, bPolylineMany);
    bench("200 个小圆（典型帧）",    iters, bManyShapes);

    std::printf("%-24s %10s %10s %12s %12s\n", "图元", "总耗时ms", "每次ms", "覆盖像素", "Mpx/s");
    std::printf("%s\n", std::string(74, '-').c_str());
    for (const auto& r : results) {
        const double per = r.ms / iters;
        const double mpx = (r.pixels > 0 && per > 0) ? (r.pixels / 1e6) / (per / 1e3) : 0.0;
        std::printf("%-24s %10.1f %10.3f %12lld %12.1f\n", r.name.c_str(), r.ms, per, r.pixels, mpx);
    }

    // 按耗时排序，突出瓶颈
    std::printf("\n按单次耗时排序（瓶颈在前）：\n");
    auto sorted = results;
    std::sort(sorted.begin(), sorted.end(),
              [](const Result& a, const Result& b) { return a.ms > b.ms; });
    for (const auto& r : sorted) {
        std::printf("  %-24s %8.3f ms/次\n", r.name.c_str(), r.ms / iters);
    }
    return 0;
}