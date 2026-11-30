#pragma once

#include <vector>

// 运行时生成的贴图数据（RGBA8）
struct Bitmap
{
    int w = 0;
    int h = 0;
    std::vector<unsigned char> px;
    Bitmap() = default;
    Bitmap(int width, int height) : w(width), h(height), px((size_t)width * height * 4, 0) {}
    unsigned char* at(int x, int y) { return &px[((size_t)y * w + x) * 4]; }
};

namespace surface
{
    // 五个表面：墙面、地面、天花、灯板、出口牌
    Bitmap wallpaper(int size, unsigned salt);
    Bitmap carpet(int size, unsigned salt);
    Bitmap ceiling(int size, unsigned salt);
    Bitmap lampPanel(int size);
    Bitmap exitPlate(int w, int h);
}
