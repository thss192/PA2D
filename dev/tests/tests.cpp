#include"pa2d.h"
using namespace pa2d;

int main() {
	Window window(640, 480, "打招呼小程序");
	Canvas canvas(640, 480);
	canvas.circle(100, 100, 50, Yellow_fill + Black_stroke)
		.sector(80, 95, 15, 230, 310, Black_stroke + no_edges)
		.sector(120, 95, 15, 230, 310, Black_stroke + no_edges)
		.sector(100, 110, 15, 30, 150, Black_stroke + no_edges);
	
	setTextAntialias(false);
	canvas.textCentered(200, 200, "琳琳，你好");
	setTextAntialias(true);
	canvas.textCentered(200, 300, "琳琳，你好");
	window.show()
		.render(canvas)
		.waitForClose();

}