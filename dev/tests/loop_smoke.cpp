// [dsh] Loop 冒烟测试：各平台都能跑，用来验证「主循环能推进、画面能上屏」。
//
// 它开一个 Loop，跑固定帧数后主动关闭。各平台的实际含义不同：
//   Windows / macOS → 真的开一个窗口
//   Linux / 无显示环境 → 无窗口模式，present 不做任何事
// 因此这个测试断言的是「循环推进了 N 帧且正常退出」，而不是「看见画面」。
#include <pa2d.h>
#include <cstdio>

using namespace pa2d;

int main() {
    const int kFrames = 10;

    Loop loop(320, 200, "PA2D Loop smoke");
    Canvas canvas(320, 200);
    loop.setFps(60);

    int frames = 0;
    bool deltaSane = true;
    while (loop.next()) {
        canvas.clear(White);
        canvas.circle(160, 100, 40, Red_fill + Black_stroke);
        canvas.textCentered(160, 30, "Loop", 20, Black);
        loop.present(canvas);

        const float dt = loop.delta();
        if (dt < 0.0f || dt > 0.25f) deltaSane = false;

        if (++frames >= kFrames) loop.close();
    }

    const bool sizeOk = (loop.width() == 320 && loop.height() == 200);
    std::printf("frames=%d deltaSane=%d sizeOk=%d\n",
                frames, (int)deltaSane, (int)sizeOk);

    if (frames != kFrames)  { std::printf("循环没有按预期推进\n"); return 2; }
    if (!deltaSane)         { std::printf("delta 超出合理范围\n"); return 2; }
    if (!sizeOk)            { std::printf("尺寸不符\n"); return 2; }

    std::printf("通过\n");
    return 0;
}