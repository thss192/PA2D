// 关键帧动画 · 图集播放
//
// 讲三件事：
//   1. 图集怎么切（一张图里横着排 N 帧）
//   2. 时间怎么驱动帧号（用 dt 累加，而不是数帧 —— 60Hz 和 144Hz 看到的节奏才一样）
//   3. 怎么把「切一块」这件事封装掉（examples/anim.h）
//
// 图集从哪来：
//   默认用代码现场画一张 4 帧的（保证任何环境都能跑）；
//   如果当前目录有 walk.png，就用它 —— 这时可以在 playground 里用
//   「本地图片」直接塞一张自己的图进去，改一下名字即可。

#include <pa2d.h>
#include "palette.h"
#include "anim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace pa2d;

const int W = 800, H = 600;

// 图集参数：4 帧，每帧 48×48，横向排列 → 整张 192×48
const int FRAME_W = 48, FRAME_H = 48, FRAME_COUNT = 4;
const int SCALE = 3;                        // 放大 3 倍，144×144，看得清

// ==================== 1. 现场画一张图集 ====================

// 画一只会「压扁再拉长」的球。每帧的宽高比不同，播起来就像在弹。
void buildSheetByCode(Buffer& sheet) {
    sheet.resize(FRAME_W * FRAME_COUNT, FRAME_H, Color(0x00000000));

    for (int f = 0; f < FRAME_COUNT; ++f) {
        // 第 0 帧最扁、第 2 帧最高 —— 用余弦做一个连续的形变
        const float t = (float)f / (float)FRAME_COUNT;
        // 压扁/拉长控制在 ±35% 以内。再夸张就会变成一根细条（第一版就是 0.15~1.15，糊成一条线）
        const float squash = 1.0f + 0.35f * std::cos(t * 6.2831853f);   // 0.65 ~ 1.35

        const float rx = 13.0f * squash;            // 横向半轴
        const float ry = 13.0f / squash;            // 纵向半轴

        // 用一个临时 Canvas 画，再拷进图集对应位置，省得手算椭圆
        Canvas one(FRAME_W, FRAME_H, 0x00000000);
        one.ellipse(FRAME_W / 2.0f, FRAME_H / 2.0f + 6.0f,
                    rx * 2.0f, ry * 2.0f, Style().fill(pal::player));
        // 高光：一个偏左上小圆，让球看起来有体积
        one.circle(FRAME_W / 2.0f - 5.0f, FRAME_H / 2.0f - 2.0f, 4.0f,
                   Style().fill(pal::playerLit));

        // 拷进图集
        const Buffer& src = one.getBuffer();
        for (int y = 0; y < FRAME_H; ++y) {
            for (int x = 0; x < FRAME_W; ++x) {
                sheet.color[(size_t)y * sheet.width + (size_t)f * FRAME_W + x] =
                    src.color[(size_t)y * src.width + x];
            }
        }
    }
}

// ==================== 2. 状态 ====================

struct Scene {
    demo::Animation anim;
    Buffer sheet;              // 图集
    bool fromFile = false;     // 图集是文件来的，还是代码画的
    float x = 120.0f;          // 球在屏幕上的位置
    float y = 300.0f;
    float vx = 180.0f;
    float vy = 0.0f;
};

// ==================== 3. 规则 ====================

void update(Scene& s, float dt, const Input& in) {
    s.anim.update(dt);

    // 左右方向键调播放速度，直观感受 fps 对动画的影响
    if (in.keyPressed(0x25)) s.anim.fps = std::max(1.0f, s.anim.fps - 1.0f);
    if (in.keyPressed(0x27)) s.anim.fps = std::min(30.0f, s.anim.fps + 1.0f);

    // 简单的来回移动 + 重力弹跳，只为让画面有变化
    s.x += s.vx * dt;
    if (s.x < 100.0f) { s.x = 100.0f; s.vx = -s.vx; }
    if (s.x > W - 100.0f) { s.x = (float)W - 100.0f; s.vx = -s.vx; }

    s.vy += 900.0f * dt;
    s.y += s.vy * dt;
    if (s.y > 430.0f) { s.y = 430.0f; s.vy = -420.0f; }
}

// ==================== 4. 绘制 ====================

void draw(Canvas& canvas, const Scene& s) {
    canvas.clear(pal::bg);

    // 顶栏
    canvas.rect(0, 0, (float)W, (float)pal::headerHeight, Style().fill(pal::surface));
    canvas.text(24, 16, "关键帧动画", 24, pal::text, FontStyle::Bold);

    char info[96];
    std::snprintf(info, sizeof(info), "%d 帧 · %.0f fps · 第 %d 帧",
                  s.anim.frames, s.anim.fps, s.anim.frame());
    canvas.text(190, 20, info, 15, pal::dim);

    // 地面
    canvas.rect(60.0f, 470.0f, (float)W - 120.0f, 3.0f, Style().fill(pal::line));

    // 主角：从图集里切当前帧贴出来
    demo::drawSheetFrame(canvas, s.sheet, s.anim, FRAME_W, FRAME_H,
                         (int)(s.x - FRAME_W * SCALE / 2.0f),
                         (int)(s.y - FRAME_H * SCALE / 2.0f), SCALE);

    // 把图集本身也画出来，标上帧边界 —— 让人看清「一张图里横着排了 4 帧」
    const int sheetY = 520;
    const int sheetScale = 1;
    demo::blitFrame(canvas, s.sheet, 0, 0, FRAME_W * FRAME_COUNT, FRAME_H,
                    60, sheetY, sheetScale);

    for (int i = 0; i <= FRAME_COUNT; ++i) {
        const int gx = 60 + i * FRAME_W;
        canvas.rect((float)gx, (float)sheetY, 1.0f, (float)FRAME_H, Style().fill(pal::faint));
    }

    canvas.text(60, sheetY - 22, s.fromFile ? "图集：walk.png" : "图集：代码现场画的", 14, pal::dim);

    // 当前帧在图集上高亮
    const int hl = 60 + s.anim.frame() * FRAME_W;
    canvas.rect((float)hl, (float)sheetY, (float)FRAME_W, (float)FRAME_H,
                Style().stroke(pal::playerLit).width(2.0f));

    canvas.textCentered(W / 2, H - 28, "← → 调整播放速度", 14, pal::dim);
}

// ==================== 5. 主循环 ====================

int main() {
    Loop loop(W, H, "Sprite Animation · PA2D");
    Canvas canvas(W, H, pal::bg);

    Scene s;
    s.anim.frames = FRAME_COUNT;
    s.anim.fps = 8.0f;

    // 先试着读文件；读不到就现场画一张。
    // 桌面端读的是当前目录下的 walk.png；Web 端对应 playground 里添加的图片素材。
    if (loadImage(s.sheet, "walk.png") && s.sheet.width >= FRAME_W * FRAME_COUNT) {
        s.fromFile = true;
    } else {
        buildSheetByCode(s.sheet);
        s.fromFile = false;
    }

    while (loop.next()) {
        const Input in = loop.input();
        const float dt = loop.delta();

        update(s, dt, in);
        draw(canvas, s);
        loop.present(canvas);
    }
    return 0;
}