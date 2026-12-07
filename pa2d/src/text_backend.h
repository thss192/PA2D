// [dsh] 文字渲染的平台后端接口（内部头，不对外安装）。
//
// 分工：
//   src/draw_text.cpp               跨平台：编码转换、排版（居中/换行/自适应字号）
//   src/platform/<平台>/text_*.cpp  平台：字体匹配、度量、光栅化
//
// 排版层只依赖下面两个原语。这样「文字落在哪」由同一份代码决定，
// 各平台只在「字形长什么样」上有差异 —— 这是三端排版一致的前提。
#pragma once
#include <string>

namespace pa2d {

    class Buffer;
    struct Color;
    class FontStyle;

    namespace text_backend {

        // 初始化渲染后端，可重复调用
        bool init();
        void shutdown();

        // 抗锯齿开关。部分平台（例如基于 Canvas2D 的实现）无法关闭，
        // 此时只需记录状态、不保证生效。
        void setAntialias(bool enable);

        // 量出一行文字的像素尺寸。失败返回 false，并把 width/height 置 0。
        bool measure(const std::wstring& text, int fontSize,
            const std::wstring& fontName, const FontStyle& style,
            int* width, int* height);

        // 把一行文字画进 buffer：左上角对齐 (x, y)，
        // 可绕 (rotCenterX, rotCenterY) 旋转。
        bool draw(Buffer& buffer, const std::wstring& text, float x, float y,
            float rotCenterX, float rotCenterY, const Color& color,
            int fontSize, const std::wstring& fontName, const FontStyle& style);

    } // namespace text_backend
} // namespace pa2d