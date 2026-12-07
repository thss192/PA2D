// Loop：可移植的作图主循环 —— 编译侧头文件
//
// 头文件分工（与 window.h / canvas.h 同一层级）：
//   loop.h        —— 库内部与源码使用者编译时用，完整声明
//   pa2d.h        —— 对外协议，只保留用户需要的表面，多余接口不暴露
//
// 实现文件请 include 本文件，不要 include pa2d.h。
#pragma once

namespace pa2d {

    class Canvas;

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

    // 可移植的作图主循环：桌面端背后是一个真实窗口，Web 端是页面画布。
    // 与 Window 的分工：Loop 只负责「推进一帧」（事件、时间、输入、上屏），
    // 窗口管理能力（菜单、光标、图标、多窗口等）仍由 Window 提供，且仅桌面可用。
    class Loop {
        struct Impl;
        Impl* pImpl_;
        friend struct Input;                 // Input 需要读取 Loop 的内部状态

    public:
        Loop(int width = 800, int height = 600, const char* title = "PA2D");
        ~Loop();
        Loop(const Loop&) = delete;          // 它代表一个真实存在的显示目标，不可拷贝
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

} // namespace pa2d