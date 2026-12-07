// [dsh] 版本信息与 CPU 能力检测 —— POSIX（Linux）实现。
//
// 与 Windows 版语义一致：AVX2 是硬性要求，不支持就打印错误并退出进程
// （而非静默降级）。检测在静态对象构造时执行，即程序启动阶段。
#include "../../../include/version.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

namespace pa2d {

    const char* VERSION_STRING = "1.0.0-beta.1";

    const char* getVersion() {
        static const std::string fullVersion = []() {
            std::string version = "PA2D v" + std::string(VERSION_STRING);
            version += " (Build: " + std::string(__DATE__) + " " + __TIME__ + ")";
#ifdef _DEBUG
            version += " [Debug]";
#else
            version += " [Release]";
#endif
            return version;
        }();
        return fullVersion.c_str();
    }

    AVX2_Verifier::AVX2_Verifier() {
#if defined(__x86_64__) || defined(__i386__)
        unsigned int a = 0, b = 0, c = 0, d = 0;
        if (__get_cpuid_max(0, nullptr) < 7) fail();
        __get_cpuid_count(7, 0, &a, &b, &c, &d);
        if (!(b & (1u << 5))) fail();      // CPUID.(EAX=7,ECX=0):EBX[bit 5] = AVX2
#else
        // 非 x86 平台（例如 ARM）暂时没有 SIMD 后端，直接失败而不是悄悄跑慢路径
        fail();
#endif
    }

    void AVX2_Verifier::fail() {
        std::fprintf(stderr,
            "PA2D requires AVX2 CPU support.\n\n"
            "Minimum: Intel Haswell (2013) / AMD Excavator (2015)\n");
        std::fflush(stderr);
        std::exit(1);
    }

} // namespace pa2d