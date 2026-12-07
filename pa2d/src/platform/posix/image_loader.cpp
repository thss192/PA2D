// [dsh] 图片加载的 POSIX 实现 —— 用 libpng 读 PNG。
//
// Windows 端用 WIC（支持 PNG/JPEG/GIF/BMP/TIFF），这里 v1 只实现 PNG：
// 其它格式返回 false 并在 stderr 明确提示，而不是悄悄返回一张空图。
// 资源 ID 那套是 Windows 专有概念，POSIX 上不存在。
#include "../../../include/image_loader.h"

#include <png.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace pa2d {

    bool loadImage(Buffer& buffer, const char* filePath) {
        if (!filePath || !*filePath) return false;

        FILE* fp = std::fopen(filePath, "rb");
        if (!fp) {
            std::fprintf(stderr, "[pa2d] loadImage: 打不开文件 %s\n", filePath);
            return false;
        }

        // 先读 8 字节魔数判断格式，给出明确提示
        unsigned char sig[8] = { 0 };
        const size_t got = std::fread(sig, 1, 8, fp);
        std::rewind(fp);
        if (got != 8 || png_sig_cmp(sig, 0, 8) != 0) {
            std::fprintf(stderr,
                "[pa2d] loadImage: %s 不是 PNG。Linux 后端 v1 只支持 PNG。\n", filePath);
            std::fclose(fp);
            return false;
        }

        png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
        if (!png) { std::fclose(fp); return false; }
        png_infop info = png_create_info_struct(png);
        if (!info) { png_destroy_read_struct(&png, nullptr, nullptr); std::fclose(fp); return false; }

        std::vector<png_byte> data;
        std::vector<png_bytep> rows;
        int width = 0, height = 0;

        if (setjmp(png_jmpbuf(png))) {
            png_destroy_read_struct(&png, &info, nullptr);
            std::fclose(fp);
            return false;
        }

        png_init_io(png, fp);
        png_read_info(png, info);

        width = (int)png_get_image_width(png, info);
        height = (int)png_get_image_height(png, info);
        png_byte colorType = png_get_color_type(png, info);
        png_byte bitDepth = png_get_bit_depth(png, info);

        // 统一成 8 位 RGBA
        if (bitDepth == 16) png_set_strip_16(png);
        if (colorType == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
        if (colorType == PNG_COLOR_TYPE_GRAY && bitDepth < 8) png_set_expand_gray_1_2_4_to_8(png);
        if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
        if (colorType == PNG_COLOR_TYPE_RGB) png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
        if (colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_GRAY_ALPHA) {
            png_set_gray_to_rgb(png);
        }
        png_read_update_info(png, info);

        const size_t rowBytes = png_get_rowbytes(png, info);
        data.resize(rowBytes * (size_t)height);
        rows.resize((size_t)height);
        for (int y = 0; y < height; ++y) rows[(size_t)y] = data.data() + rowBytes * (size_t)y;

        png_read_image(png, rows.data());
        png_destroy_read_struct(&png, &info, nullptr);
        std::fclose(fp);

        buffer.resize(width, height);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const png_byte* p = &data[rowBytes * (size_t)y + (size_t)x * 4];
                buffer.color[(size_t)y * width + x] = Color(p[3], p[0], p[1], p[2]);
            }
        }
        return true;
    }

    // 资源 ID 是 Windows 专有概念，POSIX 上不存在
    bool loadImage(Buffer&, int) {
        std::fprintf(stderr, "[pa2d] loadImage(resourceID) 仅 Windows 支持\n");
        return false;
    }

    bool loadImage(Buffer&, void*, int) {
        std::fprintf(stderr, "[pa2d] loadImage(hInstance, resourceID) 仅 Windows 支持\n");
        return false;
    }

} // namespace pa2d