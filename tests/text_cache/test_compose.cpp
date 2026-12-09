// Composing a cached line (spec 039 FR-4, FR-10; plan "How an entry is made"): the built-in font's bits become exact 0 /
// 255 coverage, a game font's texels are kept as they are, and two glyphs on one texel combine to a multiple of 17.

#include <cstdint>
#include <cstring>

#include "test.hpp"
#include "text/builtin_font.hpp"
#include "text/glyphs.hpp"
#include "text_cache/compose.hpp"

using nnh::detail::ComposeBand;

NNH_TEST(builtin_glyph_bits_exact) {
    for (int g = 0; g < nnh::detail::kGlyphCount; ++g) {
        std::uint8_t cell[64];
        nnh::detail::builtin_glyph_coverage(g, cell);
        bool same = true;
        for (int r = 0; r < 8; ++r)
            for (int c = 0; c < 8; ++c) {
                const bool on = (nnh::detail::kBuiltinFont[g][r] & (0x80 >> c)) != 0;
                same = same && cell[r * 8 + c] == (on ? 255 : 0);
            }
        CHECK(same);
    }
}

NNH_TEST(font_texels_kept) {
    std::uint8_t strip[4 * 16] = {};
    const ComposeBand band{strip, 16, 16, 0, 4};
    const std::uint8_t glyph[2 * 3] = {17, 34, 51, 68, 85, 0};
    nnh::detail::compose_piece(band, 5, 1, glyph, 3, 2, 3);
    CHECK(strip[1 * 16 + 5] == 17 && strip[1 * 16 + 7] == 51);
    CHECK(strip[2 * 16 + 5] == 68 && strip[2 * 16 + 6] == 85 && strip[2 * 16 + 7] == 0);
    CHECK(strip[0 * 16 + 5] == 0 && strip[1 * 16 + 4] == 0 && strip[1 * 16 + 8] == 0);
}

NNH_TEST(band_clips_rows_and_columns) {
    std::uint8_t band_rows[2 * 8];
    std::memset(band_rows, 0, sizeof band_rows);
    const ComposeBand band{band_rows, 8, 6, 4, 2}; // strip rows 4 and 5, 6 columns
    std::uint8_t glyph[8 * 8];
    std::memset(glyph, 255, sizeof glyph);
    nnh::detail::compose_piece(band, 3, 2, glyph, 8, 8, 8); // covers strip rows 2..9, columns 3..10
    CHECK(band_rows[0 * 8 + 3] == 255 && band_rows[1 * 8 + 5] == 255);
    CHECK(band_rows[0 * 8 + 2] == 0 && band_rows[0 * 8 + 6] == 0 && band_rows[1 * 8 + 7] == 0);
}

NNH_TEST(overlap_rounds_to_17ths) {
    CHECK(nnh::detail::combine_coverage(102, 153) == 187);
    CHECK(nnh::detail::combine_coverage(255, 17) == 255);
    CHECK(nnh::detail::combine_coverage(0, 68) == 68);
    CHECK(nnh::detail::combine_coverage(85, 0) == 85);
    for (int a = 17; a <= 255; a += 17)
        for (int b = 17; b <= 255; b += 17) {
            const int c = nnh::detail::combine_coverage(static_cast<std::uint8_t>(a), static_cast<std::uint8_t>(b));
            CHECK(c % 17 == 0 && c >= (a > b ? a : b));
        }
    std::uint8_t strip[8] = {};
    const ComposeBand band{strip, 8, 8, 0, 1};
    const std::uint8_t a[2] = {102, 102}, b[2] = {153, 0};
    nnh::detail::compose_piece(band, 0, 0, a, 2, 1, 2);
    nnh::detail::compose_piece(band, 1, 0, b, 2, 1, 2);
    CHECK(strip[0] == 102 && strip[1] == 187 && strip[2] == 0);
}
