// Web platform layer: image loading.
//
// The browser decodes the bytes (PNG/JPEG/GIF/WebP/BMP all come for free) and
// hands us straight RGBA. We convert into PA2D's BGRA-in-memory Color layout.
#include "image_loader.h"   // 靠 -I pa2d/include 解析
#include "web_abi.h"

#include <cstdlib>

namespace pa2d {

    static bool adoptRgba(Buffer& buffer, const uint8_t* rgba, int w, int h) {
        if (w <= 0 || h <= 0) return false;
        buffer.resize(w, h, Color(0));
        for (int i = 0; i < w * h; ++i) {
            Color& c = buffer.color[i];
            c.b = rgba[i * 4 + 2];
            c.g = rgba[i * 4 + 1];
            c.r = rgba[i * 4 + 0];
            c.a = rgba[i * 4 + 3];
        }
        return true;
    }

    bool loadImage(Buffer& buffer, const char* filePath) {
        uint8_t* px = nullptr;
        int w = 0, h = 0;
        if (!web::imageGet(filePath, &px, &w, &h)) return false;
        bool ok = adoptRgba(buffer, px, w, h);
        free(px);
        return ok;
    }

    bool loadImage(Buffer&, int) { return false; }
    bool loadImage(Buffer&, void*, int) { return false; }

} // namespace pa2d