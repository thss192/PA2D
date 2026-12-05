// Web platform layer: version + CPU feature gate.
//
// The desktop build refuses to start on CPUs without AVX2. WebAssembly SIMD
// is guaranteed by the browser (we gate on it at the JS layer), and SIMDe
// emulates any 256-bit paths that the engine cannot map 1:1, so there is
// nothing to verify at runtime here.
#include "../../pa2d/include/version.h"
#include <string>

namespace pa2d {

    const char* VERSION_STRING = "1.0.0-beta.1";

    const char* getVersion() {
        static const std::string fullVersion = []() {
            std::string version = "PA2D v" + std::string(VERSION_STRING);
            version += " (Web)";
            return version;
        }();
        return fullVersion.c_str();
    }

    AVX2_Verifier::AVX2_Verifier() = default;

    void AVX2_Verifier::fail() {
        __builtin_trap();
    }

} // namespace pa2d