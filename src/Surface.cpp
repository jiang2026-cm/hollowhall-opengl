#include "Surface.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 整数哈希，返回 0~1：整个程序里所有"随机"都靠它，保证无图片也有一致的花纹
    inline float hash01(int x, int y, unsigned salt)
    {
        unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u + salt * 2246822519u;
        n = (n ^ (n >> 13)) * 1274126177u;
        n ^= n >> 16;
        return (float)(n & 0xffffff) / 16777216.0f;
    }

    inline float smooth(float t) { return t * t * (3.0f - 2.0f * t); }

    // 双线性插值的格子噪声，用来做污渍、斑点这类低频花纹
    float gridNoise(float x, float y, int period, unsigned salt)
    {
        int ix = (int)std::floor(x), iy = (int)std::floor(y);
        float fx = smooth(x - ix), fy = smooth(y - iy);
        auto s = [&](int a, int b)
        {
            return hash01(((a % period) + period) % period, ((b % period) + period) % period, salt);
        };
        float v00 = s(ix, iy), v10 = s(ix + 1, iy), v01 = s(ix, iy + 1), v11 = s(ix + 1, iy + 1);
        float a = v00 + (v10 - v00) * fx;
        float b = v01 + (v11 - v01) * fx;
        return a + (b - a) * fy;
    }

    void put(Bitmap& b, int x, int y, float r, float g, float bl, float a = 1.0f)
    {
        if (x < 0 || y < 0 || x >= b.w || y >= b.h) return;
        unsigned char* p = b.at(x, y);
        p[0] = (unsigned char)(std::min(255.0f, std::max(0.0f, r * 255.0f)));
        p[1] = (unsigned char)(std::min(255.0f, std::max(0.0f, g * 255.0f)));
        p[2] = (unsigned char)(std::min(255.0f, std::max(0.0f, bl * 255.0f)));
        p[3] = (unsigned char)(std::min(255.0f, std::max(0.0f, a * 255.0f)));
    }
}

namespace surface
{
    Bitmap wallpaper(int size, unsigned salt)
    {
        Bitmap b(size, size);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                // 底色：偏灰的米黄，横向每 28 像素一道略深的压纹
                float band = 0.5f + 0.5f * std::cos((float)y / 64.0f * 6.28318f);
                float base = 0.74f + 0.030f * band;

                float fine = hash01(x / 3, y / 3, salt) * 0.008f - 0.004f;   // 纸面颗粒（两像素一块，避免满屏噪点）
                float blotch = gridNoise(x / 40.0f, y / 40.0f, 7, salt + 7); // 大面积污渍
                float grime = std::max(0.0f, blotch - 0.58f) * 0.38f;      // 只有较暗的部分才成为污点
                float seams = (x % 96 == 0 || x % 96 == 1) ? 0.06f : 0.0f; // 每隔 96 像素的接缝

                float r = base * (1.0f - grime * 0.55f) - fine - seams;
                float g = base * 0.92f * (1.0f - grime * 0.6f) - fine - seams;
                float bl = base * 0.63f * (1.0f - grime * 0.72f) - fine - seams;
                put(b, x, y, r, g, bl);
            }
        }
        return b;
    }

    Bitmap carpet(int size, unsigned salt)
    {
        Bitmap b(size, size);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                // 深棕灰的短绒：高频跳点 + 两道低频湿痕
                float speck = hash01(x, y, salt + 3);
                float fibre = hash01(x / 2, y, salt + 11);   // 拉长的绒毛感
                float base = 0.235f + 0.022f * fibre + 0.012f * speck;

                float damp = gridNoise(x / 14.0f, y / 14.0f, 16, salt + 29);
                float wet = std::max(0.0f, damp - 0.55f) * 1.4f;

                float r = base * (1.0f - wet * 0.45f) + 0.006f;
                float g = base * 0.93f * (1.0f - wet * 0.40f);
                float bl = base * 0.82f * (1.0f - wet * 0.30f) + wet * 0.02f;

                // 极稀疏的亮纤维
                if (speck > 0.985f) { r += 0.09f; g += 0.08f; bl += 0.06f; }
                put(b, x, y, r, g, bl);
            }
        }
        return b;
    }

    Bitmap ceiling(int size, unsigned salt)
    {
        Bitmap b(size, size);
        const int tile = size / 2;      // 一张贴图 2×2 块矿棉板
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                int lx = x % tile, ly = y % tile;
                float base = 0.735f;
                // 板内轻微起伏，避免一整块死白
                base += 0.018f * std::sin((float)lx / tile * 9.0f) * std::cos((float)ly / tile * 7.0f);
                base += (hash01(x / 3, y / 3, salt) - 0.5f) * 0.03f;

                float line = 0.0f;
                if (lx < 3 || ly < 3) line = 0.10f;                 // 深的板缝
                else if (lx < 6 || ly < 6) line = 0.035f;            // 板边压条

                // 天花板上的水渍：沿某几块板边缘发黄
                float streak = gridNoise(lx / 20.0f, ly / 60.0f, 8, salt + 5);
                float stain = std::max(0.0f, streak - 0.62f) * 0.55f;

                float r = base - line;
                float g = base * 0.975f - line - stain * 0.06f;
                float bl = base * 0.90f - line - stain * 0.12f;
                put(b, x, y, r, g, bl);
            }
        }
        return b;
    }

    Bitmap lampPanel(int size)
    {
        Bitmap b(size, size);
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                // 磨砂灯板：中心略亮，横向有细栅条，四周一圈金属框
                float cx = (x - size * 0.5f) / (size * 0.5f);
                float cy = (y - size * 0.5f) / (size * 0.5f);
                float rad = std::sqrt(cx * cx + cy * cy);
                float glow = 1.0f - 0.30f * rad * rad;

                float rib = 0.5f + 0.5f * std::cos((float)y * 0.42f);
                glow *= (0.92f + 0.08f * rib);

                const int frame = size / 16;
                float r = 1.0f, g = 0.965f, bl = 0.86f;
                if (x < frame || y < frame || x >= size - frame || y >= size - frame)
                {
                    r = 0.52f; g = 0.50f; bl = 0.44f;
                }
                else
                {
                    r *= glow; g *= glow; bl *= glow;
                }
                put(b, x, y, r, g, bl);
            }
        }
        return b;
    }

    Bitmap exitPlate(int w, int h)
    {
        Bitmap b(w, h);
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                // 红底 + 白色"向右奔跑的人 + 箭头"，全部按像素矩形拼出来
                float r = 0.62f, g = 0.045f, bl = 0.04f;

                float u = (float)x / w, v = (float)y / h;

                // 外框
                if (x < w * 0.03f || x > w * 0.97f || y < h * 0.06f || y > h * 0.94f)
                { r = 0.30f; g = 0.02f; bl = 0.02f; }

                // 箭头（右侧三角形 + 横杆）
                float ax = 0.72f, ay = 0.5f;
                if (u > 0.60f && u < 0.68f && std::fabs(v - ay) < 0.10f) { r = g = bl = 0.97f; }
                if (u >= 0.68f && u < 0.90f)
                {
                    float t = (u - 0.68f) / 0.22f;
                    if (std::fabs(v - ay) < 0.30f * (1.0f - t)) { r = g = bl = 0.97f; }
                }

                // 小人：头 + 躯干 + 两腿（用几段矩形近似剪影）
                float px = 0.30f, py = 0.30f;
                if (u > px - 0.035f && u < px + 0.035f && v > py && v < py + 0.09f) { r = g = bl = 0.97f; }
                if (u > px - 0.05f && u < px + 0.05f && v > py + 0.11f && v < py + 0.25f) { r = g = bl = 0.97f; }
                if (u > px - 0.10f && u < px + 0.02f && v > py + 0.25f && v < py + 0.33f) { r = g = bl = 0.97f; }
                if (u > px + 0.02f && u < px + 0.12f && v > py + 0.25f && v < py + 0.35f) { r = g = bl = 0.97f; }
                if (u > px + 0.02f && u < px + 0.14f && v > py + 0.10f && v < py + 0.16f) { r = g = bl = 0.97f; }

                put(b, x, y, r, g, bl);
            }
        }
        return b;
    }
}
