#pragma once
// Composing a cached line's coverage (spec 039 FR-4, FR-10, D68; plan "How an entry is made"): each glyph's coverage
// written into the strip at its offset — the built-in font's bits as 0 or 255, a game font's texels as read from its page
// — in bands of rows (a scratch narrower than tall lines). A texel two glyphs both cover gets a + b − a·b/255 rounded to
// the nearest multiple of 17 (the 16 levels a page holds); draw_text blends the two glyphs one after the other there,
// so those texels are the only ones that may differ (the overlap mask of the pixel tests). Pure; never allocates. Tests:
// tests/text_cache/test_compose.cpp.

#include <cstdint>

namespace nnh::detail {

/// Coverage of two glyphs on one texel; either 0 gives the other unchanged.
constexpr std::uint8_t combine_coverage(std::uint8_t a, std::uint8_t b) {
    if (a == 0) return b;
    if (b == 0) return a;
    const int v = a + b - (a * b + 127) / 255;
    const int q = (v + 8) / 17 * 17;
    return static_cast<std::uint8_t>(q > 255 ? 255 : q);
}

/// The 8 × 8 cell of built-in glyph `glyph` (text/glyphs.hpp) as 0 / 255 coverage, row-major.
void builtin_glyph_coverage(int glyph, std::uint8_t out[64]);

/// A band of a strip being composed: rows [y, y + rows) of the strip, `pitch` bytes apart, `width` columns.
struct ComposeBand {
    std::uint8_t* rows = nullptr;
    int pitch = 0;
    int width = 0;
    int y = 0;
    int rows_count = 0;
};

/// Adds a w × h coverage (`src`, rows `src_pitch` apart) at (x, y) of the strip, clipped to `band`.
void compose_piece(const ComposeBand& band, int x, int y, const std::uint8_t* src, int w, int h, int src_pitch);

} // namespace nnh::detail
