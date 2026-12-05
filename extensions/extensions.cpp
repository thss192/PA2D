/*
// extensions.cpp - 拓展渲染函数演示
//
// 函数源码公开，但并包含在当前发布版本中，可自行复制源码进行使用
*/
#include"../extensions/graphics/include/advance_draw.h"
#include "filter/include/filter.h"

// 生成一张用于演示滤镜的测试图：
// 横向渐变 + 亮圆 + 斜线 + 色块，能同时体现亮度类、边缘类、颜色类滤镜的差异
pa2d::Canvas makeFilterSource() {
	using namespace pa2d;
	Canvas src(140, 110);
	// 横向渐变底色
	for (int y = 0; y < 110; ++y) {
		for (int x = 0; x < 140; ++x) {
			uint8_t r = (uint8_t)(255 - x * 255 / 140);
			uint8_t g = (uint8_t)(x * 255 / 140);
			uint8_t b = (uint8_t)(60 + y * 160 / 110);
			src.at(x, y) = Color(r, g, b);
		}
	}
	// 亮圆：Bloom 会从这里向外扩散
	src.circle(38, 38, 24, White);
	// 斜线：边缘检测会把它勾出来（间隔拉开，避免糊成一整片）
	for (int i = -14; i < 40; i += 14) {
		src.line((float)(78 + i), 8.0f, (float)(108 + i), 102.0f, Black_stroke);
	}
	// 色块
	src.rect(92, 16, 34, 34, Red);
	return src;
}

// 把 src 应用某个滤镜后贴到 dst 的 (x, y)，并在下方写标题
void addFilterTile(pa2d::Canvas& dst, const pa2d::Canvas& src, int x, int y,
	const char* title, const std::function<void(pa2d::Buffer&)>& apply) {
	pa2d::Canvas tile = src;
	apply(tile.getBuffer());
	dst.blit(tile, x, y);
	dst.textCentered(x + 70, y + 118, title, 16, pa2d::Black);
}

// 把整个演示画面画到 canvas 上（与窗口无关，便于离屏预览/截图）
void drawDemoScene(pa2d::Canvas& canvas) {
	using namespace pa2d;

	// ==================== 一、拓展渲染函数 ====================
	// 绘制花朵
	drawFlower(canvas, 150.0f, 100.0f, 50.0f, 0.0f, 0xFF00FFFF_fill + 0xFFFF0000_stroke + 5_w);
	canvas.textCentered(150, 170, "花朵");
	// 绘制爱心
	drawHeart(canvas, 300.0f, 100.0f, 50.0f, pa2d::Red);
	canvas.textCentered(300, 170, "爱心");
	// 绘制粒子
	drawParticle(canvas, 450.0f, 100.0f, 50.0f, 0x80FF0000, 0x000000FF);
	canvas.textCentered(450, 170, "粒子");

	// ==================== 二、图像滤镜（extensions/filter）====================
	// 由 @silunuo 贡献：同一张测试图分别应用不同滤镜，方便直接对比效果
	canvas.textCentered(480, 215, "图像滤镜 extensions/filter  （贡献者 @silunuo）", 20, Black);

	const Canvas source = makeFilterSource();
	const int colX[4] = { 40, 270, 500, 730 };
	const int rowY[2] = { 245, 415 };

	// 第一行：原图对比亮度 / 模糊 / 泛光
	addFilterTile(canvas, source, colX[0], rowY[0], "原图",
		[](Buffer&) {});
	addFilterTile(canvas, source, colX[1], rowY[0], "灰度",
		[](Buffer& b) { filter::grayscale(b); });
	addFilterTile(canvas, source, colX[2], rowY[0], "高斯模糊",
		[](Buffer& b) { filter::gaussianBlur(b, 2.5f); });
	addFilterTile(canvas, source, colX[3], rowY[0], "Bloom 泛光",
		[](Buffer& b) { filter::bloom(b, 0.45f, 10, 2.2f); });

	// 第二行：颜色反转 / 边缘 / 像素化 / 晕影
	addFilterTile(canvas, source, colX[0], rowY[1], "反色",
		[](Buffer& b) { filter::invert(b); });
	addFilterTile(canvas, source, colX[1], rowY[1], "边缘检测",
		[](Buffer& b) { filter::edgeDetect(b); });
	addFilterTile(canvas, source, colX[2], rowY[1], "像素化",
		[](Buffer& b) { filter::pixelate(b, 8); });
	addFilterTile(canvas, source, colX[3], rowY[1], "晕影",
		[](Buffer& b) { filter::vignette(b, 0.8f); });

	// 底部说明
	canvas.textCentered(480, 600, "滤镜实现在 extensions/filter/filter.cpp，共 19 种，可自行复制使用", 16, Gray);
}

int main() {
	// 创建窗口
	pa2d::Window window(960, 640, "拓展函数绘制");
	// 创建画布
	pa2d::Canvas canvas(960, 640);
	// 绘制演示内容
	drawDemoScene(canvas);
	// 进行展示
	window.show()
		.render(canvas)
		.waitForClose();
	return 0;
}
