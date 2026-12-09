// 像素内存序自检：同一份代码分别在 BGRA 与 RGBA 模式下编译，断言颜色语义一致。
// 只依赖 pa2d.h（Color 是纯头文件实现），不需要链接库。
#include <pa2d.h>
#include <cstdio>
#include <cstdint>

using namespace pa2d;

static int g_fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf("  FAIL: %s\n", msg); ++g_fails; } } while (0)

int main() {
    // 1) 字面量构造：0xAARRGGBB 在任何平台都必须表示红色
    Color red(0xFFFF0000u);
    CHECK(red.r == 255 && red.g == 0 && red.b == 0 && red.a == 255, "0xFFFF0000 应为不透明红");

    // 2) 字段构造与字面量必须等价
    Color red2((uint8_t)255, (uint8_t)0, (uint8_t)0);
    CHECK(red2.data == red.data, "字段构造与字面量应得到相同数据");

    // 3) 四参构造（含 alpha）
    Color half(128, 255, 0, 0);
    CHECK(half.r == 255 && half.b == 0 && half.a == 128, "四参构造通道错位");

    // 4) alpha 覆盖构造
    Color tinted(64, red);
    CHECK(tinted.r == 255 && tinted.b == 0 && tinted.a == 64, "alpha 覆盖构造破坏了 RGB");

    // 5) 内存字节序本身
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&red.data);
#ifdef PA2D_PIXEL_RGBA
    const char* expect = "RGBA";
    CHECK(bytes[0] == 255 && bytes[1] == 0 && bytes[2] == 0 && bytes[3] == 255,
          "RGBA 模式下内存字节应为 R,G,B,A");
#else
    const char* expect = "BGRA";
    CHECK(bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 255 && bytes[3] == 255,
          "BGRA 模式下内存字节应为 B,G,R,A");
#endif

    // 6) 绿色 / 蓝色也要对，避免只测了对称的一例
    Color green(0xFF00FF00u), blue(0xFF0000FFu);
    CHECK(green.g == 255 && green.r == 0 && green.b == 0, "绿色字面量错位");
    CHECK(blue.b == 255 && blue.r == 0 && blue.g == 0, "蓝色字面量错位");

    std::printf("[%s] 颜色自检: %s (%d 处失败)\n", expect, g_fails ? "FAIL" : "PASS", g_fails);
    return g_fails ? 1 : 0;
}