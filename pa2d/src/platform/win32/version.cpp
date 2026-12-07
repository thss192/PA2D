#include"../../../include/version.h"
#include <windows.h>
#include <string>
// [dsh] Portable CPUID wrapper: MSVC provides __cpuid/__cpuidex; GCC/Clang use <cpuid.h>.
#if defined(_MSC_VER)
#include <intrin.h>
#define PA2D_CPUID(out, leaf)          __cpuid((out), (leaf))
#define PA2D_CPUID_EX(out, leaf, sub)  __cpuidex((out), (leaf), (sub))
#else
#include <cpuid.h>
static inline void pa2d_cpuid_ex(int out[4], int leaf, int subleaf) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    __get_cpuid_count((unsigned)leaf, (unsigned)subleaf, &a, &b, &c, &d);
    out[0] = (int)a; out[1] = (int)b; out[2] = (int)c; out[3] = (int)d;
}
#define PA2D_CPUID(out, leaf)          pa2d_cpuid_ex((out), (leaf), 0)
#define PA2D_CPUID_EX(out, leaf, sub)  pa2d_cpuid_ex((out), (leaf), (sub))
#endif
namespace pa2d {
    // ==================== 版本信息 ====================
    const char* VERSION_STRING = "1.0.0-beta.1";
    // 获取完整版本信息
    const char* getVersion() {
        // 使用静态局部变量保证线程安全和一次性初始化
        static const std::string fullVersion = []() {
            std::string version = "PA2D v" + std::string(VERSION_STRING);

            // 添加构建时间
            version += " (Build: " + std::string(__DATE__) + " " + __TIME__ + ")";

            // 构建配置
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
        int info[4];
        PA2D_CPUID(info, 0);
        if (info[0] < 7) fail();
        PA2D_CPUID_EX(info, 7, 0);
        if (!(info[1] & (1 << 5))) fail();
    }
    void AVX2_Verifier::fail() {
        MessageBoxA(nullptr,
            "PA2D requires AVX2 CPU support.\n\n"
            "Minimum: Intel Haswell (2013) / AMD Excavator (2015)",
            "CPU Not Supported",
            MB_OK | MB_ICONERROR);
        ExitProcess(1);
    }
}