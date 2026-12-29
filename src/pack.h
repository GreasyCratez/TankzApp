// pack.h - reads art.bin, made by tools/pack.py.
// SPDX-License-Identifier: MIT
#pragma once
#include "canvas.h"
#define STBI_NO_STDIO
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_image.h"
#pragma GCC diagnostic pop

namespace tz {

struct Pack
{
    std::map<std::string, Picture> pictures; std::map<std::string, Font> fonts;

    // "TZP1", then for each part: kind, 15 letters of name, 4 numbers, size, bytes
    bool load(const uint8_t* d, size_t n)
    {
        if (n < 8 || std::memcmp(d, "TZP1", 4)) return false;
        size_t at = 4;
        while (at < n)
        {
            if (n - at < 36) return false;
            const char kind = (char)d[at]; const std::string name(reinterpret_cast<const char*>(d + at + 1), ::strnlen(reinterpret_cast<const char*>(d + at + 1), 15));
            int v[4]; std::memcpy(v, d + at + 16, 16); uint32_t size; std::memcpy(&size, d + at + 32, 4); at += 36;
            if (size > n - at || !part(kind, name, v, d + at, size)) return false;
            at += size;
        }
        return true;
    }

private:
    bool part(char kind, const std::string& name, const int* v, const uint8_t* d, uint32_t size)
    {
        if (kind == 'P')
        {
            int w, h, c; uint8_t* p = stbi_load_from_memory(d, (int)size, &w, &h, &c, 4);
            if (!p) return false;
            Picture& o = pictures[name]; o.w = w; o.h = h; o.solid = c == 3; o.px.resize((size_t)(w * h));
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
            {
                const uint8_t* s = p + 4 * (y * w + x); const uint32_t a = s[3], k = a + (a >> 7);
                o.px[(size_t)((w - 1 - x) * h + y)] = a << 24 | (s[0] * k >> 8) << 16 | (s[1] * k >> 8) << 8 | (s[2] * k >> 8);
            }
            stbi_image_free(p);
            return true;
        }
        if (kind == 'F')
        {
            Font& f = fonts[name]; f.height = v[0]; size_t at = 0;
            for (auto& g : f.g)
            {
                if (at + 10 > size) return false;
                int16_t q[5]; std::memcpy(q, d + at, 10); at += 10; g.w = q[0]; g.h = q[1]; g.ox = q[2]; g.oy = q[3]; g.adv = q[4];
                const size_t m = (size_t)(g.w * g.h); if (g.w < 0 || g.h < 0 || at + m > size) return false;
                g.a.assign(d + at, d + at + m); at += m;
            }
            return true;
        }
        return false;
    }
};

} // namespace tz
