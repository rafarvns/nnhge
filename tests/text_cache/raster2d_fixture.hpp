#pragma once
// A test-side 2D compositor (spec 039 AC-2's unit form; plan "Test strategy"): the fake platform's recorded sprites of one
// frame drawn into an RGB picture with the textures' copies the fake keeps (RGBA, or coverage as white with that alpha),
// nearest sampling and 8-bit "source over" blending, so a frame drawn by glyphs and one drawn from a cache can be compared
// pixel by pixel. Also the overlap mask: pixels where two different characters' non-transparent texels land (the only
// ones FR-4 lets differ). Sprites without rotation or flips only (what text records).

#include <cstdint>
#include <vector>

#include "nnh/gfx.hpp"
#include "nnh/platform/video.hpp"
#include "nnh/platform_fake.hpp"

namespace raster_test {

using Item = nnh::platform::DrawItem2D;

struct Picture {
    int width = 400, height = 240;
    std::vector<std::uint8_t> rgb;   ///< width × height × 3
    std::vector<std::uint8_t> hits;  ///< characters whose non-transparent texels landed on each pixel (capped at 255)
    std::vector<std::int16_t> owner; ///< the last such character, −1 for none
    std::vector<std::uint8_t> mask;  ///< 1 where two different characters' texels landed
};

/// The texel (r, g, b, a) of a texture the fake made, or transparent outside it.
inline void texel(nnh::platform::TextureHandle t, int x, int y, std::uint8_t out[4]) {
    int w = 0, h = 0;
    out[0] = out[1] = out[2] = out[3] = 0;
    if (const std::uint8_t* c = nnh::platform_fake::alpha_texture_coverage(t, w, h)) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        out[0] = out[1] = out[2] = 255;
        out[3] = c[y * w + x];
        return;
    }
    if (const std::uint8_t* p = nnh::platform_fake::rgba_texture_pixels(t, w, h)) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        for (int k = 0; k < 4; ++k) out[k] = p[(y * w + x) * 4 + k];
    }
}

/// Draws `items` (one screen's, in order) over `background`. `glyph_color`: the colour that closes a character's items
/// (shadow and outline items come before their glyph) for the overlap mask (compare with the glyph picture's mask: a
/// cached strip holds many characters).
inline Picture draw(const std::vector<Item>& items, nnh::Color background, nnh::Color glyph_color, int width = 400) {
    Picture p;
    p.width = width;
    const std::size_t n = static_cast<std::size_t>(p.width) * p.height;
    p.rgb.resize(n * 3);
    for (std::size_t i = 0; i < n; ++i) p.rgb[i * 3] = background.r, p.rgb[i * 3 + 1] = background.g, p.rgb[i * 3 + 2] = background.b;
    p.hits.assign(n, 0);
    p.owner.assign(n, -1);
    p.mask.assign(n, 0);
    std::int16_t character = 0;
    for (const Item& it : items) {
        if (it.kind != Item::Kind::Sprite) continue;
        const int x0 = static_cast<int>(it.x), y0 = static_cast<int>(it.y);
        const int w = static_cast<int>(it.w), h = static_cast<int>(it.h);
        for (int dy = 0; dy < h; ++dy) {
            for (int dx = 0; dx < w; ++dx) {
                const int sx = x0 + dx, sy = y0 + dy;
                if (sx < 0 || sy < 0 || sx >= p.width || sy >= p.height) continue;
                std::uint8_t t[4];
                texel(it.texture, it.region.x + dx * it.region.w / w, it.region.y + dy * it.region.h / h, t);
                const int a = t[3] * it.color.a / 255;
                if (a == 0) continue;
                const std::size_t at = static_cast<std::size_t>(sy) * p.width + sx;
                const int src[3] = {t[0] * it.color.r / 255, t[1] * it.color.g / 255, t[2] * it.color.b / 255};
                for (int k = 0; k < 3; ++k) p.rgb[at * 3 + k] = static_cast<std::uint8_t>((src[k] * a + p.rgb[at * 3 + k] * (255 - a) + 127) / 255);
                if (p.owner[at] != character) {
                    if (p.owner[at] >= 0) p.mask[at] = 1;
                    p.owner[at] = character;
                    if (p.hits[at] < 255) ++p.hits[at];
                }
            }
        }
        const nnh::Color c = it.color;
        if (c.r == glyph_color.r && c.g == glyph_color.g && c.b == glyph_color.b && c.a == glyph_color.a) ++character;
    }
    return p;
}

/// Pixels that differ outside `mask` (a's mask when null).
inline int differences(const Picture& a, const Picture& b, const std::vector<std::uint8_t>* mask = nullptr) {
    const std::vector<std::uint8_t>& m = mask != nullptr ? *mask : a.mask;
    int d = 0;
    for (std::size_t i = 0; i < m.size(); ++i) {
        if (m[i] != 0) continue;
        d += a.rgb[i * 3] != b.rgb[i * 3] || a.rgb[i * 3 + 1] != b.rgb[i * 3 + 1] || a.rgb[i * 3 + 2] != b.rgb[i * 3 + 2];
    }
    return d;
}

inline int mask_count(const Picture& p) {
    int n = 0;
    for (const std::uint8_t m : p.mask) n += m;
    return n;
}

} // namespace raster_test
