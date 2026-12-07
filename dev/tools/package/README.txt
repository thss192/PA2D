PA2D 图形库 —— 免安装包
=========================

这个包里没有安装程序，也不需要管理员权限：解压到任意目录即可使用。


目录结构
--------
  sdk/include/pa2d.h         头文件（唯一的公共接口）
  sdk/lib/x64/…              x64 的 Release(pa2d.lib) / Debug(pa2dd.lib)
  sdk/lib/x86/…              x86（Win32）的 Release / Debug
  sdk/version.txt            版本与构建信息
  template/                  可直接运行的示例工程（x64 与 Win32 都配好了）


最快的用法（Visual Studio）
--------------------------
  1. 双击 template\PA2DDemo.sln
  2. 按 F5
  方向键移动圆，关闭窗口退出。

工程里已经配好头文件与库目录（相对路径），不需要再改任何设置。


用 CMake
--------
  cd template
  cmake -S . -B build -A x64
  cmake --build build --config Release


在自己的项目里使用
------------------
  1. 把 sdk\include 加入「附加包含目录」
  2. 把 sdk\lib\x64（或 x86）加入「附加库目录」
  3. #include <pa2d.h> 即可
  pa2d.h 里的 #pragma comment(lib) 会自动选择 Debug/Release 对应的库。

  最小代码：

      #include <pa2d.h>
      using namespace pa2d;

      int main() {
          Loop loop(800, 600, "Hello");
          Canvas canvas(800, 600);
          while (loop.next()) {
              canvas.clear(White);
              canvas.circle(400, 300, 100, Red_fill);
              loop.present(canvas);
          }
      }


要求
----
  - Windows 7 及以上
  - Visual Studio 2019 / 2022（或 GCC 13+ / Clang）
  - C++17（模板工程已按 x64 与 Win32 各配好一套设置）
  - CPU 需支持 AVX2（Intel Haswell 2013+ / AMD Excavator 2015+）
    不支持的机器启动时会弹窗提示并退出


校验这个包
----------
  同一版本的 SHA256 会公布在下载页与 GitHub Release 上。
  校验方法（Windows）：

      certutil -hashfile pa2d-<版本>-win64.zip SHA256

  这个包不含可执行安装程序，解压后你可以直接查看全部内容。
  所有源码在 https://github.com/thss192/PA2D


官网 / 文档
-----------
  https://PrismArch.cn