// Composing a cached line's coverage (compose.hpp).

#include "text_cache/compose.hpp"

#include "text/builtin_font.hpp"

namespace nnh::detail {

void builtin_glyph_coverage(int glyph, std::uint8_t out[64]) {
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 8; ++c) out[r * 8 + c] = (kBuiltinFont[glyph][r] & (0x80 >> c)) != 0 ? 255 : 0;
}

void compose_piece(const ComposeBand& band, int x, int y, const std::uint8_t* src, int w, int h, int src_pitch) {
    const int r0 = y > band.y ? y : band.y;
    const int r1 = y + h < band.y + band.rows_count ? y + h : band.y + band.rows_count;
    const int c0 = x > 0 ? x : 0;
    const int c1 = x + w < band.width ? x + w : band.width;
    for (int r = r0; r < r1; ++r) {
        const std::uint8_t* s = src + (r - y) * src_pitch;
        std::uint8_t* d = band.rows + (r - band.y) * band.pitch;
        for (int c = c0; c < c1; ++c) d[c] = combine_coverage(d[c], s[c - x]);
    }
}

} // namespace nnh::detail
