// Web platform layer: Window.
//
// PA2D's desktop window is a Win32 HWND with a background message thread.
// In the browser the page owns the <canvas>; this implementation keeps the
// same synchronous API (show/render/waitForClose, event callbacks, input
// state) on top of shared memory, so ordinary PA2D sample code runs unchanged.
#include "../../pa2d/include/window.h"
#include "../../pa2d/include/canvas.h"
#include "../../pa2d/include/buffer.h"
#include "web_abi.h"
#include "frame_convert.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace pa2d {

    namespace {
        std::string wideToUtf8(const wchar_t* s) {
            std::string out;
            if (!s) return out;
            for (size_t i = 0; s[i]; ++i) {
                unsigned cp = (unsigned)s[i];
                if (cp < 0x80) out.push_back((char)cp);
                else if (cp < 0x800) {
                    out.push_back((char)(0xC0 | (cp >> 6)));
                    out.push_back((char)(0x80 | (cp & 0x3F)));
                } else {
                    out.push_back((char)(0xE0 | (cp >> 12)));
                    out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                    out.push_back((char)(0x80 | (cp & 0x3F)));
                }
            }
            return out;
        }

        Color fromColorRef(Window::COLORREF c) {
            // COLORREF is 0x00BBGGRR
            return Color(255, (uint8_t)(c & 0xFF), (uint8_t)((c >> 8) & 0xFF), (uint8_t)((c >> 16) & 0xFF));
        }
    }

    // 报告一次"Web 端不支持/仅部分支持"，避免同一能力反复刷控制台。
    // 去重键用字符串字面量的指针（所有调用点都传字面量）。
    static void notSupported(const char* what) {
        static const char* seen[24];
        static int count = 0;
        for (int i = 0; i < count; ++i) if (seen[i] == what) return;
        if (count < 24) seen[count++] = what;
        web::log(what);
    }

    struct Window::Impl {
        int width = 640, height = 480;
        std::string title = "PA2D";
        bool visible = false;
        bool closed = false;

        KeyCallback onKey;
        MouseCallback onMouse;
        ResizeCallback onResize;
        CloseCallback onClose;
        CharCallback onChar;
        FocusCallback onFocus;
        MenuCallback onMenu;
        FileListCallback onFileDrop;
        FileListCallback onClipboardFiles;

        bool resizable = true, borderless = false, titlebarless = false, fullscreen = false;
        bool alwaysOnTop = false, maximized = false, minimized = false;
        int minW = 0, minH = 0, maxW = 0, maxH = 0;
        bool showMin = true, showMax = true, showClose = true;
        std::string clipboard;

        Buffer scratch;
        std::vector<uint8_t> rgba;
    };

    // ==================== construction ====================
    Window::Window(int w, int h, const char* title) {
        pImpl_ = new Impl();
        pImpl_->width = w > 0 ? w : 640;
        pImpl_->height = h > 0 ? h : 480;
        pImpl_->title = title ? title : "PA2D";
        pImpl_->scratch.resize(pImpl_->width, pImpl_->height, Color(0xFF0B0C10));
        web::setCanvas(pImpl_->width, pImpl_->height, pImpl_->title.c_str());
    }

    Window::Window(const Window& rhs) {
        pImpl_ = new Impl(*rhs.pImpl_);
    }

    Window::Window(Window&& rhs) noexcept : pImpl_(rhs.pImpl_) {
        rhs.pImpl_ = new Impl();
    }

    Window& Window::operator=(const Window& rhs) {
        if (this != &rhs) { *pImpl_ = *rhs.pImpl_; }
        return *this;
    }

    Window& Window::operator=(Window&& rhs) noexcept {
        if (this != &rhs) { delete pImpl_; pImpl_ = rhs.pImpl_; rhs.pImpl_ = new Impl(); }
        return *this;
    }

    Window::~Window() { delete pImpl_; }

    // ==================== state ====================
    Window::HWND Window::getHandle() const { return nullptr; }
    int Window::width() const { return pImpl_->width; }
    int Window::height() const { return pImpl_->height; }
    bool Window::isOpen() const { return pImpl_->visible && !pImpl_->closed; }
    bool Window::isClosed() const { return pImpl_->closed || web::closed(); }
    bool Window::isVisible() const { return pImpl_->visible; }
    bool Window::isMaximized() const { return pImpl_->maximized; }
    bool Window::isMinimized() const { return pImpl_->minimized; }
    bool Window::isFullscreen() const { return pImpl_->fullscreen; }

    // ==================== lifecycle ====================
    Window& Window::show() {
        pImpl_->visible = true;
        web::setCanvas(pImpl_->width, pImpl_->height, pImpl_->title.c_str());
        return *this;
    }

    Window& Window::hide() { pImpl_->visible = false; return *this; }
    Window& Window::close() { pImpl_->closed = true; return *this; }
    Window& Window::setVisible(bool v) { pImpl_->visible = v; return *this; }
    Window& Window::focus() { return *this; }

    template <typename ImplT>
    static void pumpEvents(ImplT* impl) {
        int ev[6];
        while (web::pollEvent(ev)) {
            switch (ev[0]) {
                case 1:
                    if (impl->onKey) impl->onKey(KeyEvent{ ev[1], ev[2] != 0 });
                    break;
                case 2:
                    if (impl->onMouse) impl->onMouse(MouseEvent{ ev[1], ev[2], ev[3], ev[4] != 0, ev[5] });
                    break;
                case 3:
                    if (impl->onChar) impl->onChar((wchar_t)ev[1]);
                    break;
                case 4:
                    impl->width = ev[1];
                    impl->height = ev[2];
                    if (impl->onResize) impl->onResize(ev[1], ev[2]);
                    break;
                case 5:
                    if (impl->onFocus) impl->onFocus(ev[1] != 0);
                    break;
                case 6:
                    if (!impl->onClose || impl->onClose()) impl->closed = true;
                    break;
                default: break;
            }
        }
    }

    void Window::waitForClose() {
        while (!pImpl_->closed && !web::closed()) {
            pumpEvents(pImpl_);
            if (pImpl_->closed) break;
            web::waitEvents(16);
        }
        pImpl_->closed = true;
    }

    // ==================== geometry ====================
    Window& Window::setPosition(int, int) {
        notSupported("Window::setPosition —— Web 端窗口位置由页面布局决定，此调用被忽略");
        return *this;
    }
    Window& Window::setClientSize(int w, int h) {
        pImpl_->width = w; pImpl_->height = h;
        pImpl_->scratch.resize(w, h, Color(0xFF0B0C10));
        web::setCanvas(w, h, pImpl_->title.c_str());
        return *this;
    }
    Window& Window::setWindowSize(int w, int h) { return setClientSize(w, h); }
    PointInt Window::getPosition() const {
        notSupported("Window::getPosition —— Web 端没有窗口坐标，恒返回 (0,0)");
        return PointInt{ 0, 0 };
    }
    Size Window::getClientSize() const { return Size{ pImpl_->width, pImpl_->height }; }
    Size Window::getWindowSize() const { return Size{ pImpl_->width, pImpl_->height }; }

    // ==================== rendering ====================
    template <typename ImplT>
    static void presentBuffer(ImplT* impl, const Buffer& buf) {
        const int n = impl->width * impl->height;
        impl->rgba.resize((size_t)n * 4);
        // [dsh] 原来是逐像素 4 次移位的标量循环，实测 800x600 下 2.40 ms，
        // 比光栅本身还贵。改为 frame_convert.h 里的 SIMD 版（每条指令 4 像素）。
        web::bgraToRgba(reinterpret_cast<const uint32_t*>(buf.color),
                        impl->rgba.data(), (size_t)n);
        web::present(impl->rgba.data(), impl->width, impl->height);
    }

    Window& Window::render(const Canvas& canvas, int destX, int destY, int srcX, int srcY,
                           int width, int height, bool clearBackground, COLORREF bgColor) {
        return render(canvas.getBuffer(), destX, destY, srcX, srcY, width, height, clearBackground, bgColor);
    }

    Window& Window::render(const Buffer& buffer, int destX, int destY, int srcX, int srcY,
                           int width, int height, bool clearBackground, COLORREF bgColor) {
        int sw = width > 0 ? width : buffer.width - srcX;
        int sh = height > 0 ? height : buffer.height - srcY;
        sw = std::min(sw, buffer.width - srcX);
        sh = std::min(sh, buffer.height - srcY);

        // [dsh] 快路径：源已完整覆盖整帧时，scratch 的"先清屏再逐像素拷贝"
        // 完全是多余的（清屏会被随后整帧覆盖，拷贝只是等长平移）。
        // 实测这两步在 800x600 下合计 0.66 ms，跳过即可省掉。
        // 必须同时要求 buffer 尺寸等于窗口尺寸：presentBuffer 按行连续读取，
        // 若画布比窗口大（行跨距不同），线性读取会读到错误的像素。
        if (destX == 0 && destY == 0 && srcX == 0 && srcY == 0 &&
            buffer.width == pImpl_->width && buffer.height == pImpl_->height &&
            sw == pImpl_->width && sh == pImpl_->height) {
            pumpEvents(pImpl_);
            presentBuffer(pImpl_, buffer);
            return *this;
        }

        Buffer& dst = pImpl_->scratch;
        if (dst.width != pImpl_->width || dst.height != pImpl_->height)
            dst.resize(pImpl_->width, pImpl_->height, Color(0xFF0B0C10));
        if (clearBackground) {
            Color bg = fromColorRef(bgColor);
            std::fill(dst.color, dst.color + (size_t)dst.width * dst.height, bg);
        }
        for (int y = 0; y < sh; ++y) {
            int ty = destY + y;
            if (ty < 0 || ty >= dst.height) continue;
            for (int x = 0; x < sw; ++x) {
                int tx = destX + x;
                if (tx < 0 || tx >= dst.width) continue;
                dst.color[(size_t)ty * dst.width + tx] = buffer.color[(size_t)(srcY + y) * buffer.width + (srcX + x)];
            }
        }
        pumpEvents(pImpl_);
        presentBuffer(pImpl_, dst);
        return *this;
    }

    Window& Window::renderCentered(const Canvas& canvas, bool clearBackground, COLORREF bgColor) {
        int dx = (pImpl_->width - canvas.width()) / 2;
        int dy = (pImpl_->height - canvas.height()) / 2;
        return render(canvas, dx, dy, 0, 0, -1, -1, clearBackground, bgColor);
    }

    Window& Window::renderCentered(const Buffer& buffer, bool clearBackground, COLORREF bgColor) {
        int dx = (pImpl_->width - buffer.width) / 2;
        int dy = (pImpl_->height - buffer.height) / 2;
        return render(buffer, dx, dy, 0, 0, -1, -1, clearBackground, bgColor);
    }

    // ==================== events ====================
    Window& Window::onKey(KeyCallback cb) { pImpl_->onKey = std::move(cb); return *this; }
    Window& Window::onMouse(MouseCallback cb) { pImpl_->onMouse = std::move(cb); return *this; }
    Window& Window::onResize(ResizeCallback cb) { pImpl_->onResize = std::move(cb); return *this; }
    Window& Window::onClose(CloseCallback cb) { pImpl_->onClose = std::move(cb); return *this; }
    Window& Window::onChar(CharCallback cb) { pImpl_->onChar = std::move(cb); return *this; }
    Window& Window::onFocus(FocusCallback cb) { pImpl_->onFocus = std::move(cb); return *this; }
    Window& Window::onMenu(MenuCallback cb) { pImpl_->onMenu = std::move(cb); return *this; }
    Window& Window::onFileDrop(FileListCallback cb) { pImpl_->onFileDrop = std::move(cb); return *this; }
    Window& Window::onClipboardFiles(FileListCallback cb) { pImpl_->onClipboardFiles = std::move(cb); return *this; }
    Window& Window::disableClipboardFiles() { pImpl_->onClipboardFiles = nullptr; return *this; }

    // ==================== input state ====================
    Point Window::getMousePosition() const { return Point((float)web::mouseX(), (float)web::mouseY()); }
    bool Window::isMouseInWindow() const { return web::mouseInCanvas(); }
    bool Window::isMouseButtonPressed(int button) const { return web::mouseDown(button); }
    bool Window::isKeyPressed(int vkCode) const { return web::keyDown(vkCode); }
    bool Window::isShiftPressed() const { return web::keyDown(16); }
    bool Window::isCtrlPressed() const { return web::keyDown(17); }
    bool Window::isAltPressed() const { return web::keyDown(18); }

    // ==================== window control ====================
    Window& Window::maximize() {
        notSupported("Window::maximize —— Web 端窗口控件由浏览器管理，仅更新状态标志");
        pImpl_->maximized = true; return *this;
    }
    Window& Window::minimize() {
        notSupported("Window::minimize —— Web 端窗口控件由浏览器管理，仅更新状态标志");
        pImpl_->minimized = true; return *this;
    }
    Window& Window::restore() {
        notSupported("Window::restore —— Web 端窗口控件由浏览器管理，仅更新状态标志");
        pImpl_->maximized = pImpl_->minimized = false; return *this;
    }
    Window& Window::flash(bool) {
        notSupported("Window::flash —— Web 端没有任务栏闪烁，此调用被忽略");
        return *this;
    }
    Window& Window::setResizable(bool v) { pImpl_->resizable = v; return *this; }
    Window& Window::setAlwaysOnTop(bool v) { pImpl_->alwaysOnTop = v; return *this; }
    Window& Window::setBorderless(bool v) { pImpl_->borderless = v; return *this; }
    Window& Window::setTitlebarless(bool v) { pImpl_->titlebarless = v; return *this; }
    Window& Window::setFullscreen(bool v) {
        pImpl_->fullscreen = v;
        web::setCanvas(pImpl_->width, pImpl_->height, pImpl_->title.c_str());
        return *this;
    }
    Window& Window::setMinSize(int w, int h) { pImpl_->minW = w; pImpl_->minH = h; return *this; }
    Window& Window::setMaxSize(int w, int h) { pImpl_->maxW = w; pImpl_->maxH = h; return *this; }
    Window& Window::setMinimizeButton(bool v) { pImpl_->showMin = v; return *this; }
    Window& Window::setMaximizeButton(bool v) { pImpl_->showMax = v; return *this; }
    Window& Window::setCloseButton(bool v) { pImpl_->showClose = v; return *this; }

    // ==================== appearance ====================
    Window& Window::setTitle(const char* title) {
        pImpl_->title = title ? title : "";
        web::setCanvas(pImpl_->width, pImpl_->height, pImpl_->title.c_str());
        return *this;
    }
    Window& Window::setTitle(const wchar_t* title) { return setTitle(wideToUtf8(title).c_str()); }
    std::string Window::getTitle() const { return pImpl_->title; }

    // 光标、图标、鼠标捕获：Web 端没有系统级对应物（光标可用 CSS 实现，尚未接）
    Window& Window::setCursor(HCURSOR) {
        notSupported("Window::setCursor —— Web 端暂无光标 API，可用 CSS cursor 替代");
        return *this;
    }
    Window& Window::setCursorDefault() { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorWait() { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorCross() { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorHand() { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorText() { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorVisibility(bool) { notSupported("Window::setCursor* —— Web 端暂无光标 API"); return *this; }
    Window& Window::setCursorPosition(int, int) { notSupported("Window::setCursorPosition —— Web 端无法移动系统光标"); return *this; }
    Window& Window::setIcon(HICON) {
        notSupported("Window::setIcon —— Web 端窗口图标由页面 <link rel=icon> 决定");
        return *this;
    }
    Window& Window::setIconFromResource(int) {
        notSupported("Window::setIconFromResource —— Web 端没有资源系统");
        return *this;
    }
    Window& Window::setMouseCapture(bool) {
        notSupported("Window::setMouseCapture —— Web 端没有鼠标捕获，事件已局限在 canvas 内");
        return *this;
    }

    // ==================== clipboard ====================
    bool Window::setClipboardText(const std::string& text) { pImpl_->clipboard = text; return true; }
    std::string Window::getClipboardText() { return pImpl_->clipboard; }
    bool Window::setClipboardText(const std::wstring& text) { pImpl_->clipboard = wideToUtf8(text.c_str()); return true; }
    std::wstring Window::getClipboardTextW() {
        std::wstring out;
        for (unsigned char c : pImpl_->clipboard) out.push_back((wchar_t)c);
        return out;
    }
    bool Window::hasClipboardText() const { return !pImpl_->clipboard.empty(); }
    std::vector<std::string> Window::getClipboardFiles() {
        notSupported("Window::getClipboardFiles —— 浏览器不允许读取剪贴板里的文件列表");
        return {};
    }
    bool Window::hasClipboardFiles() const { return false; }
    Window& Window::enableFileDrop(bool) {
        notSupported("Window::enableFileDrop —— Web 端应使用 <input type=file> 或页面拖放");
        return *this;
    }

    // ==================== menus ====================
    // Web 端没有原生菜单栏。这里必须返回 nullptr —— 返回一个假句柄会让
    // 调用方的判空逻辑全部通过，然后菜单静默不出现，比崩溃更难排查。
    Window& Window::setMenu(HMENU) {
        notSupported("Window::setMenu —— Web 端没有原生菜单栏");
        return *this;
    }
    Window::HMENU Window::createMenu() {
        notSupported("Window::createMenu —— Web 端没有原生菜单栏，返回 nullptr；请用页面按钮替代");
        return nullptr;
    }
    Window::HMENU Window::createPopupMenu() {
        notSupported("Window::createPopupMenu —— Web 端没有原生菜单栏，返回 nullptr；请用页面按钮替代");
        return nullptr;
    }
    Window& Window::appendMenuItem(HMENU, const char*, int, bool) { return *this; }
    Window& Window::appendMenuSeparator(HMENU) { return *this; }
    Window& Window::appendMenuPopup(HMENU, const char*, HMENU) { return *this; }
    Window& Window::destroyMenu(HMENU) { return *this; }

    // ==================== system ====================
    Point getGlobalMousePosition() { return Point((float)web::mouseX(), (float)web::mouseY()); }
    Point getScreenSize() { return Point(1280, 720); }
    Point getWorkAreaSize() { return Point(1280, 720); }
    double getDpiScale() { return 1.0; }

} // namespace pa2d

