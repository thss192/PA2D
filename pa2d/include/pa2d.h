#pragma once
#include <cstddef>
// PA2D - CPU-Side Software 2D Graphics Library
// Copyright (c) 2025 PrismArch
//
// Repository:    https://github.com/thss192/PA2D
// Documentation: https://PrismArch.cn
// Version:       1.0.0-beta1 (2025-12-20)
// License:       MIT (see LICENSE.md)
//
// Features:
//   - CPU software renderer with AVX2 optimization
//   - Thread-per-window architecture
//   - Multi-window support: one canvas can be displayed by several windows
//
// Requirements:
//   - Windows / Linux / macOS / WebAssembly (Emscripten)
//   - C++17 compiler
//   - AVX2 for the fastest path; other targets map SIMD through SIMDe
#include <vector>
#include <array> 
#include <cstdint>
#include <string>
#include <functional>
namespace pa2d {
    // ==================== VERSION ====================
    const char* getVersion();
    // ==================== CPU REQUIREMENT ====================
    // AVX2 hardware requirement check - executes at program startup
    // If CPU lacks AVX2 support, displays error message and terminates
    static const struct AVX2_Verifier {
        AVX2_Verifier();
    }AVX2_CHECK_INSTANCE;
    // ==================== Color(ARGB) ====================
    // !!! 必须与 pa2d/include/color.h 里的定义保持一致 !!!
    // 本文件对外安装、要求自包含，所以结构体在这里另写了一份；
    // 库内部编译走 color.h。两份不一致会直接导致颜色错乱。
    // 像素的内存字节序（注意：不是数值格式，数值始终是 0xAARRGGBB）：
    //
    //   默认      BGRA  —— 对齐 Win32 的 DIB / GDI
    //   Web      RGBA  —— 浏览器的 ImageData 就是 RGBA
    //
    // Web 端没有 Win32 的约束，而每次上屏都要做一次 BGRA→RGBA 的通道交换
    // （800x600 实测 0.22 ms/帧，占一帧 7%）。直接在内存里就用 RGBA，
    // 这次交换就不存在了。
    //
    // 想在其它平台强制某种序，定义 PA2D_PIXEL_BGRA 或 PA2D_PIXEL_RGBA 即可。
#if defined(__EMSCRIPTEN__) && !defined(PA2D_PIXEL_BGRA)
#define PA2D_PIXEL_RGBA 1
#endif
    struct Color {
        union { 
            uint32_t data, argb;
#ifdef PA2D_PIXEL_RGBA
            struct { uint8_t r, g, b, a; };
#else
            struct { uint8_t b, g, r, a; };
#endif
            struct { uint32_t rgb : 24, _ : 8; };
        };
        Color() :data(0) {}
#ifdef PA2D_PIXEL_RGBA
        // 公示的数值格式始终是 0xAARRGGBB，但 RGBA 内存序要求字节是 R,G,B,A，
        // 所以存之前把 R 和 B 对调。这样 0xFFFF0000 在任何平台都表示红色。
        Color(uint32_t argb) : data(
            (argb & 0xFF00FF00u) | ((argb & 0x00FF0000u) >> 16) | ((argb & 0x000000FFu) << 16)) {}
#else
        Color(uint32_t argb) :data(argb) {}
#endif
        Color(uint8_t a, uint8_t r, uint8_t g, uint8_t b) :a(a), r(r), g(g), b(b) {}
        Color(uint8_t r, uint8_t g, uint8_t b) : a(255), r(r), g(g), b(b) {}
        Color(uint8_t alpha, const Color& base) : data(((uint32_t)alpha << 24) | (base.data & 0x00FFFFFF)) {}
        operator uint32_t() const { return data; }
    };
    extern const Color White, Black, None, Red, Green, Blue, Cyan, Magenta, Yellow, Gray, LightGray, DarkGray;
    // ==================== BUFFER ====================
    // Pixel buffer container with SIMD-optimized operations
    // Note: For best performance, access color pointer directly instead of using at()
    // All rendering is off-screen to Buffers - Window renders Buffer to display
    struct Buffer {
        Color* color;        // Direct pixel data access (row-major layout)
        int width, height;
        Buffer(int width = 0, int height = 0, const Color& color = None);
        Buffer(const Buffer& rhs);
        Buffer(Buffer&& rhs) noexcept;
        ~Buffer();
        size_t size() const { return (size_t)width * height; }
        Color& at(int x, int y);
        const Color& at(int x, int y) const;
        void resize(int width, int height, const Color& color = None);
        void clear(const Color& color = None);
        Buffer& operator=(const Buffer& rhs);
        Buffer& operator=(Buffer&& rhs) noexcept;
        explicit operator bool() const { return color && width > 0 && height > 0; }
    };
    // ==================== TEXT STYLES ====================
    // Windows GDI text rendering (anti-aliasing optional)
    void setTextAntialias(bool enable);
    // String encoding configuration
    enum class TextEncoding { ANSI, UTF8};
    TextEncoding getTextEncoding();
    void setTextEncoding(TextEncoding encoding);
    class FontStyle {
        int styleBits_;
        float italicAngle_, rotationAngle_;
    public:
        static const FontStyle Regular, Bold, Italic, Underline, Strikeout;
        FontStyle italicAngle(float angle) const;
        FontStyle rotation(float angle) const;
        FontStyle operator|(const FontStyle& rhs) const;
        bool operator&(const FontStyle& rhs) const;
        bool operator==(const FontStyle& rhs) const;
    };
    // ==================== GEOMETRY STYLE ====================
    // Fluent-style drawing configuration with user-defined literals
    // Use: Style().fill(Red).stroke(Black).width(2.0f) 
    // Or:  0xffff0000_fill + 0xff000000_stroke + 2.0_w + 5.0_r
    struct Style {
        Color fill_;        Style& fill(Color);
        Color stroke_;      Style& stroke(Color);
        float width_;       Style& width(float);
        float radius_ ;     Style& radius(float);
        // [dsh] 三态：-1 = 未设置(按默认开处理) / 0 = 关 / 1 = 开
        signed char arc_;          Style& arc(bool);
        signed char edges_;        Style& edges(bool);
        Style(Color fill_ = 0, Color stroke_ = 0, float width_ = 1.0f, float radius_ = 0.0f, bool arc_ = true, bool edges_ = true);
        Style operator+(const Style& rhs) const;
        Style& operator+=(const Style& rhs);
    };
    // ==================== GEOMETRY OBJECTS ====================
    // Geometry objects with unified transformation interface
    struct Point {
        float x, y;
        Point() :x(0), y(0) {};
        Point(float x, float y);
        Point operator+(const Point& rhs) const;    Point& operator+=(const Point& rhs);
        Point operator-(const Point& rhs) const;    Point& operator-=(const Point& rhs);
        Point operator+(float rhs) const;           Point& operator+=(float rhs);
        Point operator-(float rhs) const;           Point& operator-=(float rhs);
        Point operator*(float rhs) const;           Point& operator*=(float rhs);
        Point operator/(float rhs) const;           Point& operator/=(float rhs);
        Point operator-() const;
        bool operator==(const Point& rhs) const;
        bool operator!=(const Point& rhs) const;
        friend Point operator*(float scalar, const Point& point);
        Point& translate(float dx, float dy);
        Point& scale(float scale);
        Point& scale(float scaleX, float scaleY);
        Point& rotate(float angle, float centerX = 0, float centerY = 0);
    };
    struct PointInt { int x, y; };
    struct Size { int width, height; };
    class Rect;
    // ==================== SHAPE SYSTEM MACROS ====================
    // Helper macros for uniform shape interface declaration
    // Note: Geometric transformations default to origin (0,0) 
    //       Use OnSelf variants for transformations around shape's own center
    class Shape {
    public:
        enum class GeometryType { POINTS, LINE, POLYGON, RECT, TRIANGLE, CIRCLE, ELLIPTIC, SECTOR, RAY };
        GeometryType getType() const { return type_; }
#define PA2D_SHAPE_API(ClassName, PureVirtual) \
    virtual ClassName& translate(float dx, float dy) PureVirtual; \
    virtual ClassName& translate(Point delta) PureVirtual; \
    virtual ClassName& scale(float scale) PureVirtual; \
    virtual ClassName& scale(float scaleX, float scaleY) PureVirtual; \
    virtual ClassName& scaleOnSelf(float scaleX, float scaleY) PureVirtual; \
    virtual ClassName& scaleOnSelf(float scale) PureVirtual; \
    virtual ClassName& rotate(float angle) PureVirtual; \
    virtual ClassName& rotate(float angle, float centerX, float centerY) PureVirtual; \
    virtual ClassName& rotate(float angle, Point center) PureVirtual; \
    virtual ClassName& rotateOnSelf(float angle) PureVirtual; \
    virtual bool contains(Point point) const PureVirtual; \
    virtual Rect getBoundingBox() const PureVirtual; \
    virtual Point getCenter() const PureVirtual;
        PA2D_SHAPE_API(Shape, = 0);
    private:
        GeometryType type_ = GeometryType::POINTS;
    };
    struct Points : public Shape {
        std::vector<Point> points;
        Points();
        Points(int size);
        Points(const std::vector<Point>& points);
        PA2D_SHAPE_API(Points, override)
        Points& operator=(const std::vector<Point>& points);
        operator std::vector<Point>() const;
        operator const std::vector<Point>& () const;
    };
    class Line : public Shape {
        Point start_, end_;
    public:
        Line();
        Line(float x0, float y0, float x1, float y1);
        Line(const Point& start, const Point& end);
        Line& start(float x, float y); Line& start(const Point& start);
        Line& end(float x, float y);   Line& end(const Point& end);
        Point& start();                Point start() const;
        Point& end();                  Point end() const;
        PA2D_SHAPE_API(Line, override)
        operator std::vector<Point>() const;
    };
    class Polygon : public Shape {
        Points points_;
    public:
        Polygon();
        Polygon(const std::vector<Point>& points);
        std::vector<Point>& getPoints();    const std::vector<Point>& getPoints() const;
        PA2D_SHAPE_API(Polygon, override)
        Polygon& operator=(const std::vector<Point>& vec);
        operator std::vector<Point>() const;
        operator const std::vector<Point>& () const;
    };
    class Rect : public Shape {
        Point center_;
        float width_, height_, rotation_;
        mutable std::array<Point, 4> cachedVertices_;
        mutable bool verticesDirty_;
    public:
        Rect();
        Rect(float centerX, float centerY, float width, float height, float rotation = 0.0f);
        Rect(const std::vector<Point>& points);
        Rect& center(const Point& center);  Rect& center(float x, float y);
        Rect& width(float width);           float width() const;
        Rect& height(float height);         float height() const;
        Rect& rotation(float rotation);     float rotation() const;
        Point center() const;
        auto begin();   auto begin() const;
        auto end();     auto end() const;
        PA2D_SHAPE_API(Rect, override)
        Point& operator[](size_t index);
        const Point& operator[](size_t index) const;
        Rect& operator=(const std::vector<Point>& points);
        operator std::vector<Point>() const;
    };
    class Triangle : public Shape {
        std::array<Point, 3> vertices_;
    public:
        Triangle();
        Triangle(const Point& p0, const Point& p1, const Point& p2);
        Triangle(float x0, float y0, float x1, float y1, float x2, float y2);
        Triangle(const std::vector<Point>& points);
        auto begin();   auto begin() const;
        auto end();     auto end() const;
        PA2D_SHAPE_API(Triangle, override)
        Point& operator[](size_t index);
        const Point& operator[](size_t index) const;
        Triangle& operator=(const std::vector<Point>& points);
        operator std::vector<Point>() const;
    };
    class Elliptic : public Shape {
        Point center_;
        float width_, height_, rotation_;
    public:
        Elliptic();
        Elliptic(float centerX, float centerY, float width, float height, float rotation = 0.0f);
        Elliptic& x(float x);                   float x() const;
        Elliptic& y(float y);                   float y() const;
        Elliptic& center(const Point& center);  Elliptic& center(float x, float y);
        Elliptic& width(float width);           float width() const;
        Elliptic& height(float height);         float height() const;
        Elliptic& rotation(float rotation);     float rotation() const;
        Point& center();                        Point center() const;
        PA2D_SHAPE_API(Elliptic, override)
        operator Point() const;
    };
    class Circle : public Shape {
        Point center_;
        float radius_;
    public:
        Circle();
        Circle(float centerX, float centerY, float radius);
        Circle(const Point& center, float radius);
        Circle& x(float x);                     float x() const;
        Circle& y(float y);                     float y() const;
        Circle& center(const Point& center);    Circle& center(float x, float y);
        Circle& radius(float radius);           float radius() const;
        Point& center();                        Point center() const;
        PA2D_SHAPE_API(Circle, override)
        operator Point() const;
    };
    class Sector : public Shape {
        Point center_;
        float radius_, startAngle_, endAngle_;
    public:
        Sector();
        Sector(Point center, float radius, float startAngle = 0.0f, float endAngle = 360.0f);
        Sector(float centerX, float centerY, float radius, float startAngle = 0.0f, float endAngle = 360.0f);
        Sector& x(float x);                     float x() const;
        Sector& y(float y);                     float y() const;
        Sector& center(const Point& center);    Sector& center(float x, float y);
        Sector& radius(float radius);           float radius() const;
        Sector& startAngle(float startAngle);   float startAngle() const;
        Sector& endAngle(float endAngle);       float endAngle() const;
        Point& center();                        Point center() const;
        PA2D_SHAPE_API(Sector, override)
        operator Point() const;
    };
    class Ray : public Shape {
        Point start_, end_;
    public:
        Ray();
        Ray(float x1, float y1, float x2, float y2);
        Ray(const Point& start, const Point& end);
        Ray(const Point& start, float length = 0.0f, float angle = 0.0f);
        Ray& start(float x, float y);           Ray& start(const Point& start);
        Ray& end(float x, float y);             Ray& end(const Point& end);
        Ray& angle(float angle);                float angle() const;
        Ray& length(float length);              float length() const;
        Point start() const;
        Point end() const;
        Ray& toEnd();
        Ray& stretch(float factor);
        Ray& spin(float angle);
        PA2D_SHAPE_API(Ray, override)
        operator std::vector<Point>() const;
    };
#undef PA2D_SHAPE_API
    // ==================== PATH BUILDER ====================
    class Path {
        class Builder {
            std::vector<Point> points_;
        public:
            Builder(float startX, float startY);
            Builder(const Builder&) = delete;
            Builder& operator=(const Builder&) = delete;
            Builder(Builder&&) = default;
            Builder& operator=(Builder&&) = default;
            Builder move(float dx, float dy)&&;
            Builder moveTo(float x, float y)&&;
            Builder translate(float dx, float dy)&&;
            Builder scale(float scale)&&;
            Builder scale(float scaleX, float scaleY)&&;
            Builder scaleOnSelf(float scale)&&;
            Builder scaleOnSelf(float scaleX, float scaleY)&&;
            Builder rotate(float angle)&&;
            Builder rotate(float angle, float centerX, float centerY)&&;
            Builder rotateOnSelf(float angle)&&;
            template<typename T>T to()&& { return T(std::move(points_)); }
            template<typename T>operator T()&& { return T(std::move(points_)); }
            template<typename T>operator T()& { return T(points_); }
            template<typename T>operator T() const& = delete;
        };
        Path() = delete;
    public:
        static Builder from(float x, float y);
        static Builder from(const Point& start);
    };
    // ==================== CANVAS ====================
    // High-level drawing interface (proxy for Buffer API)
    // Each Canvas contains an internal Buffer with automatic management
    // All drawing operations are anti-aliased by default
    class Canvas {
        Buffer buffer_;
    public:
        Canvas();
        Canvas(int width, int height, Color background = White);
        Canvas(const Canvas& rhs);
        Canvas(Canvas&& rhs) noexcept;
        Canvas(const Buffer& rhs);
        Canvas(Buffer&& rhs) noexcept;
        Canvas& operator=(const Canvas& rhs);
        Canvas& operator=(Canvas&& rhs) noexcept;
        Canvas& operator=(const Buffer& rhs);
        Canvas& operator=(Buffer&& rhs) noexcept;
        Canvas(const char* filePath);
        Canvas(int resourceID);
        int width() const;
        int height() const;
        Color& at(int x, int y);
        const Color& at(int x, int y) const;
        Buffer& getBuffer();
        const Buffer& getBuffer() const; 
        // ==================== IMAGE OPERATIONS ====================
        bool loadImage(const char* filePath, int width = -1, int height = -1);
        bool loadImage(int resourceID, int width = -1, int height = -1);
        Canvas& clear(Color color = White);
        Canvas& crop(int left, int top, int width, int height);
        Canvas& blit(const Canvas& src, int DstX = 0, int DstY = 0);
        Canvas& resize(int width, int height);
        Canvas& resizeBuffer(int newWidth, int newHeight, uint32_t color = White);
        // ==================== BASIC SHAPES ====================
        Canvas& line(float startX, float startY, float endX, float endY, const Style& style);
        Canvas& polyline(const std::vector<Point>& points, const Style& style, bool closed = false);
        Canvas& polygon(const std::vector<Point>& vertices, const Style& style);
        Canvas& triangle(float x0, float y0, float x1, float y1, float x2, float y2, const Style& style);
        Canvas& rect(float left, float top, float width, float height, const Style& style);
        Canvas& rect(float centerX, float centerY, float width, float height, float angle, const Style& style);
        Canvas& circle(float centerX, float centerY, float radius, const Style& style);
        Canvas& ellipse(float centerX, float centerY, float width, float height, const Style& style);
        Canvas& ellipse(float centerX, float centerY, float width, float height, float angle, const Style& style);
        Canvas& sector(float centerX, float centerY, float radius, float startAngle, float endAngle, const Style& style);
        // ==================== OBJECT-ORIENTED DRAWING ====================
        Canvas& draw(const Shape& shape, const Style& style);
        // ==================== IMAGE BLENDING ====================
        Canvas& blend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255, int mode = 0);
        Canvas& alphaBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        Canvas& addBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        Canvas& multiplyBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        Canvas& screenBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        Canvas& overlayBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        Canvas& destAlphaBlend(const Canvas& src, int dstX = 0, int dstY = 0, int alpha = 255);
        // ==================== IMAGE TRANSFORM DRAWING ====================
        Canvas& draw(const Canvas& src, float centerX, float centerY, int alpha = 255);
        Canvas& drawResized(const Canvas& src, float centerX, float centerY, int width, int height);
        Canvas& drawScaled(const Canvas& src, float centerX, float centerY, float scaleX, float scaleY);
        Canvas& drawScaled(const Canvas& src, float centerX, float centerY, float scale);
        Canvas& drawRotated(const Canvas& src, float centerX, float centerY, float rotation);
        Canvas& drawTransformed(const Canvas& src, float centerX, float centerY, float scale, float rotation);
        Canvas& drawTransformed(const Canvas& src, float centerX, float centerY, float scaleX, float scaleY, float rotation);
        // ==================== IMAGE TRANSFORM COPIES ====================
        Canvas cropped(int left, int top, int width, int height) const;
        Canvas resized(int width, int height) const;
        Canvas scaled(float scaleX, float scaleY) const;
        Canvas scaled(float scale) const;
        Canvas rotated(float rotation) const;
        Canvas transformed(float scale, float rotation) const;
        Canvas transformed(float scaleX, float scaleY, float rotation) const;
        // ==================== TEXT RENDERING ====================
        // 三个「放文字」的函数分工如下（三者都支持 '\n' 强制换行）：
        //   text()          —— 从 (x,y) 起按原样画，不管有多宽，不换行
        //   textCentered()  —— 以 (centerX,centerY) 为中心，多行整体垂直居中
        //   textInRect()    —— 排进矩形：按 rectWidth 自动换行（字号不变），
        //                      每行水平居中、整体垂直居中；超出部分照常绘制不裁剪
        //   textFitRect()   —— 在 textInRect 基础上自动选字号：先试 preferredFontSize，
        //                      放得下就用它，否则二分找出能让内容完整放进矩形的最大字号
        Canvas& text(int x, int y, const std::wstring& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::wstring& fontName = L"Microsoft YaHei");
        Canvas& text(int x, int y, const std::string& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::string& fontName = "Microsoft YaHei");
        Canvas& textCentered(int centerX, int centerY, const std::wstring& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::wstring& fontName = L"Microsoft YaHei");
        Canvas& textCentered(int centerX, int centerY, const std::string& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::string& fontName = "Microsoft YaHei");
        Canvas& textInRect(int rectX, int rectY, int rectWidth, int rectHeight, const std::wstring& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::wstring& fontName = L"Microsoft YaHei");
        Canvas& textInRect(int rectX, int rectY, int rectWidth, int rectHeight, const std::string& text, int fontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::string& fontName = "Microsoft YaHei");
        Canvas& textFitRect(int rectX, int rectY, int rectWidth, int rectHeight, const std::wstring& text, int preferredFontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::wstring& fontName = L"Microsoft YaHei");
        Canvas& textFitRect(int rectX, int rectY, int rectWidth, int rectHeight, const std::string& text, int preferredFontSize = 16, const Color& color = 0xFF000000, FontStyle style = FontStyle::Regular, const std::string& fontName = "Microsoft YaHei");
    };
    // ==================== WINDOW ====================
    // Thread-per-window architecture (background message loops)
    // Multiple windows supported - avoid concurrent Canvas access across threads
    // Note: Windows are created hidden - must call window.show() to display
    //       Windows use explicit rendering - call render() after show() and for content updates
    //       Resize may clip content - listen to onResize event and re-render accordingly
    struct KeyEvent {
        int key;
        bool pressed;
    };
    struct MouseEvent {
        int x, y;
        int button;       // Button identifier: 0=Left, 1=Right, 2=Middle, -1=Wheel, -2=Move, -3=Leave
        bool pressed;     // Press/release for buttons
        int wheelDelta;   // Wheel increment
    };
    // Event callback type definitions
    using KeyCallback = std::function<void(const KeyEvent&)>;
    using MouseCallback = std::function<void(const MouseEvent&)>;
    using ResizeCallback = std::function<void(int, int)>;
    using CharCallback = std::function<void(wchar_t)>;
    using FocusCallback = std::function<void(bool)>;
    using CloseCallback = std::function<bool()>;
    using MenuCallback = std::function<void(int)>;
    using FileListCallback = std::function<void(const std::vector<std::string>&)>;
    // ============= WINDOWS HANDLE TYPES =============
    class Window {
    public:
        // These are defined as void* to avoid conflicts with windows.h
        using HWND = void*;
        using HMENU = void*;
        using HICON = void*;
        using HCURSOR = void*;
        using COLORREF = unsigned long;
        // ==================== CONSTRUCTION & DESTRUCTION ====================
        // Window objects support both copy and move semantics for flexible window management.
        Window(int width = -1, int height = -1, const char* title="PA2D");
        Window(const Window& rhs);
        Window(Window&& rhs) noexcept;
        Window& operator=(const Window& rhs);
        Window& operator=(Window&& rhs) noexcept;
        ~Window();
        // ==================== HANDLE ACCESS ====================
        HWND getHandle() const;
        // ==================== WINDOW STATE ====================
        int width() const;
        int height() const;
        bool isOpen() const;
        bool isClosed() const;
        bool isVisible() const;
        bool isMaximized() const;
        bool isMinimized() const;
        bool isFullscreen() const;
        // ==================== WINDOW OPERATIONS ====================
        Window& show();
        Window& hide();
        Window& close();
        Window& setVisible(bool visible);
        Window& focus();
        // ==================== BLOCKING WAIT ====================
        // Note: Blocks this thread until the window is closed
        void waitForClose();
        // ==================== SIZE & POSITION ====================
        Window& setPosition(int x, int y);
        PointInt getPosition() const;
        Window& setClientSize(int width, int height);
        Size getClientSize() const;
        Window& setWindowSize(int width, int height);
        Size getWindowSize() const;
        // ==================== RENDERING ====================
        Window& render(const Canvas& canvas, int destX = 0, int destY = 0, int srcX = 0, int srcY = 0, int width = -1, int height = -1, bool clearBackground = true, COLORREF bgColor = 0);
        Window& render(const Buffer& buffer, int destX = 0, int destY = 0, int srcX = 0, int srcY = 0, int width = -1, int height = -1, bool clearBackground = true, COLORREF bgColor = 0);
        Window& renderCentered(const Canvas& canvas, bool clearBackground = true, COLORREF bgColor = 0);
        Window& renderCentered(const Buffer& buffer, bool clearBackground = true, COLORREF bgColor = 0);
        // ==================== EVENT CALLBACKS ====================
        Window& onKey(KeyCallback cb);
        Window& onMouse(MouseCallback cb);
        Window& onResize(ResizeCallback cb);
        Window& onClose(CloseCallback cb);
        Window& onChar(CharCallback cb);
        Window& onFocus(FocusCallback cb);
        Window& onMenu(MenuCallback cb);
        Window& onFileDrop(FileListCallback cb);
        Window& onClipboardFiles(FileListCallback cb);
        Window& disableClipboardFiles();
        // ==================== INPUT STATE ====================
        Point getMousePosition() const;
        bool isMouseInWindow() const;
        bool isMouseButtonPressed(int button) const;
        bool isKeyPressed(int vkCode) const;
        bool isShiftPressed() const;
        bool isCtrlPressed() const;
        bool isAltPressed() const;
        // ==================== WINDOW CONTROL ====================
        Window& maximize();
        Window& minimize();
        Window& restore();
        Window& flash(bool flashTitleBar = true);
        Window& setResizable(bool resizable);
        Window& setAlwaysOnTop(bool onTop);
        Window& setBorderless(bool borderless);
        Window& setTitlebarless(bool titlebarless);
        Window& setFullscreen(bool fullscreen);
        Window& setMinSize(int minWidth, int minHeight);
        Window& setMaxSize(int maxWidth, int maxHeight);
        Window& setMinimizeButton(bool show);
        Window& setMaximizeButton(bool show);
        Window& setCloseButton(bool show);
        // ==================== APPEARANCE ====================
        Window& setTitle(const char* title);
        Window& setTitle(const wchar_t* title);
        std::string getTitle() const;
        Window& setCursor(HCURSOR cursor);
        Window& setCursorDefault();
        Window& setCursorWait();
        Window& setCursorCross();
        Window& setCursorHand();
        Window& setCursorText();
        Window& setCursorVisibility(bool visible);
        Window& setCursorPosition(int x, int y);
        Window& setIcon(HICON icon);
        Window& setIconFromResource(int resourceId);
        // ==================== INPUT ====================
        Window& setMouseCapture(bool capture);
        // ==================== CLIPBOARD ====================
        bool setClipboardText(const std::string& text);
        std::string getClipboardText();
        bool setClipboardText(const std::wstring& text);
        std::wstring getClipboardTextW();
        bool hasClipboardText() const;
        std::vector<std::string> getClipboardFiles();
        bool hasClipboardFiles() const;
        Window& enableFileDrop(bool enable = true);
        // ==================== MENU ====================
        Window& setMenu(HMENU menu);
        HMENU createMenu();
        HMENU createPopupMenu();
        Window& appendMenuItem(HMENU menu, const char* text, int id, bool enabled = true);
        Window& appendMenuSeparator(HMENU menu);
        Window& appendMenuPopup(HMENU menu, const char* text, HMENU popupMenu);
        Window& destroyMenu(HMENU menu);
    private:
        struct Impl;Impl* pImpl_;
    };
    // ==================== INPUT ====================
    // 键盘/鼠标状态查询（纯轮询，没有回调）。
    // 数据由 Loop::next() 每帧刷新一次，因此同一帧内多次查询结果一致。
    // 注意：桌面端读取的是系统级按键状态，窗口失去焦点时依然有效；
    //       Web 端只在画布获得焦点时有效。
    struct Input {
        bool keyDown(int vkCode) const;      // 持续按住
        bool keyPressed(int vkCode) const;   // 本帧刚按下（上一帧松开、这一帧按下）
        bool mouseDown(int button) const;    // 0=左 1=右 2=中
        int  mouseX() const;
        int  mouseY() const;
        bool mouseInView() const;            // 鼠标是否在画面范围内
    private:
        friend class Loop;
        const void* state_ = nullptr;        // 指向 Loop 的内部状态，外部不可见
    };
    // ==================== LOOP ====================
    // 可移植的作图主循环：桌面端背后是一个真实窗口，Web 端是页面画布。
    // 与 Window 的分工：Loop 只负责「推进一帧」（事件、时间、输入、上屏），
    // 窗口管理能力（菜单、光标、图标、多窗口等）仍由 Window 提供，且仅桌面可用。
    // 想要一份代码在两端都能跑，就只用 Loop。
    class Loop {
        struct Impl;
        Impl* pImpl_;
        friend struct Input;   // Input 需要读取 Loop 的内部状态
    public:
        Loop(int width = 800, int height = 600, const char* title = "PA2D");
        ~Loop();
        Loop(const Loop&) = delete;              // 它代表一个真实存在的显示目标，不可拷贝
        Loop& operator=(const Loop&) = delete;

        // 推进一帧：按目标帧率节流、刷新输入、计算 delta。返回 false 表示该退出。
        bool next();
        // 把画布内容显示出来
        void present(const Canvas& canvas);
        // 请求退出：下一次 next() 返回 false
        void close();

        void  setFps(int fps);   // 0 = 不限帧
        int   fps() const;       // 返回 setFps 设置的目标帧率
        float delta() const;     // 距上一帧的秒数，已钳制在 0.25s 内
        int   width() const;
        int   height() const;
        Input input() const;     // 轻量值类型，内部只含一个指针
    };
    // ==================== SYSTEM  ====================
    Point getGlobalMousePosition();
    Point getScreenSize();
    Point getWorkAreaSize();
    double getDpiScale();
    // ==================== BUFFER API ====================
    // Direct buffer manipulation
    // Canvas acts as a proxy layer over these functions - each Canvas contains an internal Buffer
    void line(Buffer& buffer, float startX, float startY, float endX, float endY, const Color& color, float width);
    void polyline(Buffer& buffer, const std::vector<Point>& points, const Color& color, float width, bool closed);
    void polygon(Buffer& buffer, const std::vector<Point>& vertices, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void triangle(Buffer& buffer, float x0, float y0, float x1, float y1, float x2, float y2, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void rect(Buffer& buffer, float left, float top, float width, float height, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void rect(Buffer& buffer, float centerX, float centerY, float width, float height, float angle, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void roundRect(Buffer& buffer, float left, float top, float width, float height, const Color& fillColor, const Color& strokeColor, float radius, float strokeWidth);
    void roundRect(Buffer& buffer, float centerX, float centerY, float width, float height, float angle, const Color& fillColor, const Color& strokeColor, float radius, float strokeWidth);
    void circle(Buffer& buffer, float centerX, float centerY, float radius, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void ellipse(Buffer& buffer, float centerX, float centerY, float width, float height, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void ellipse(Buffer& buffer, float centerX, float centerY, float width, float height, float angle, const Color& fillColor, const Color& strokeColor, float strokeWidth);
    void sector(Buffer& buffer, float centerX, float centerY, float radius, float startAngle, float endAngle, const Color& fillColor, const Color& strokeColor, float strokeWidth, bool arc, bool edges);
    bool loadImage(Buffer& buffer, const char* filePath);
    bool loadImage(Buffer& buffer, int resourceID);
    bool loadImage(Buffer& buffer, void* data, int size);
    void drawResized(Buffer& dest, const Buffer& src, float centerX, float centerY, int width, int height);
    void drawScaled(Buffer& dest, const Buffer& src, float centerX, float centerY, float scaleX, float scaleY);
    void drawScaled(Buffer& dest, const Buffer& src, float centerX, float centerY, float scale);
    void drawRotated(Buffer& dest, const Buffer& src, float centerX, float centerY, float rotation);
    void drawTransformed(Buffer& dest, const Buffer& src, float centerX, float centerY, float scale, float rotation);
    void drawTransformed(Buffer& dest, const Buffer& src, float centerX, float centerY, float scaleX, float scaleY, float rotation);
    Buffer crop(const Buffer& src, int left, int top, int width, int height);
    Buffer resized(const Buffer& src, int width, int height);
    Buffer scaled(const Buffer& src, float scaleX, float scaleY);
    Buffer scaled(const Buffer& src, float scale);
    Buffer rotated(const Buffer& src, float rotation);
    Buffer transformed(const Buffer& src, float scale, float rotation);
    Buffer transformed(const Buffer& src, float scaleX, float scaleY, float rotation);
    void alphaBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    void blit(const Buffer& src, Buffer& dst, int dstX = 0, int dstY = 0);
    void addBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    void multiplyBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    void screenBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    void overlayBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    void destAlphaBlend(const Buffer& src, Buffer& dest, int x, int y, int alpha);
    bool text(Buffer& buffer, float x, float y, const std::wstring& text, int fontSize, const Color& color, const FontStyle& style, const std::wstring& fontName);
    bool text(Buffer& buffer, float x, float y, const std::string& text, int fontSize, const Color& color, const FontStyle& style, const std::string& fontName);
    bool textCentered(Buffer& buffer, float centerX, float centerY, const std::wstring& text, int fontSize, const Color& color, const FontStyle& style, const std::wstring& fontName);
    bool textCentered(Buffer& buffer, float centerX, float centerY, const std::string& text, int fontSize, const Color& color, const FontStyle& style, const std::string& fontName);
    bool textInRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::wstring& text, int fontSize, const Color& color, const FontStyle& style, const std::wstring& fontName);
    bool textInRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::string& text, int fontSize, const Color& color, const FontStyle& style, const std::string& fontName);
    bool textFitRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::wstring& text, int preferredFontSize, const Color& color, const FontStyle& style, const std::wstring& fontName);
    bool textFitRect(Buffer& buffer, float rectX, float rectY, float rectWidth, float rectHeight, const std::string& text, int preferredFontSize, const Color& color, const FontStyle& style, const std::string& fontName);
     }
    // String 版本
#ifndef PA2D_DISABLE_LITERALS
inline pa2d::Style operator"" _fill(unsigned long long hex) { return pa2d::Style().fill((uint32_t)hex); }
inline pa2d::Style operator"" _stroke(unsigned long long hex) { return pa2d::Style().stroke((uint32_t)hex); }
inline pa2d::Style operator"" _w(long double w) { return pa2d::Style().width((float)w); }
inline pa2d::Style operator"" _w(unsigned long long w) { return pa2d::Style().width((float)w); }
inline pa2d::Style operator"" _r(long double r) { return pa2d::Style().radius((float)r); }
inline pa2d::Style operator"" _r(unsigned long long r) { return pa2d::Style().radius((float)r); }
namespace pa2d {extern const Style
    arc,    no_arc,    // Sector arc control
    edges,  no_edges,  // Sector edges control
    White_fill,     White_stroke,
    Black_fill,     Black_stroke,
    None_fill,      None_stroke,
    Red_fill,       Red_stroke,
    Green_fill,     Green_stroke,
    Blue_fill,      Blue_stroke,
    Cyan_fill,      Cyan_stroke,
    Magenta_fill,   Magenta_stroke,
    Yellow_fill,    Yellow_stroke,
    Gray_fill,      Gray_stroke,
    LightGray_fill, LightGray_stroke,
    DarkGray_fill,  DarkGray_stroke;
    uint32_t parseColorString(const char* str, size_t len);
}
// Supported formats: "#RRGGBB", "#AARRGGBB", "R,G,B", "A,R,G,B"
inline pa2d::Style operator"" _fill(const char* str, size_t len) { return pa2d::Style().fill(pa2d::parseColorString(str, len)); }
inline pa2d::Style operator"" _stroke(const char* str, size_t len) { return pa2d::Style().stroke(pa2d::parseColorString(str, len)); }
#endif

#ifdef _WIN32
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "WindowsCodecs.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#endif

#ifdef _DEBUG
#pragma comment(lib, "pa2dd.lib")
#else
#pragma comment(lib, "pa2d.lib")
#endif