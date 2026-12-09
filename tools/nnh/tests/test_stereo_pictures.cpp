// Anaglyph and side-by-side pictures (spec 041 FR-15, T5.1; AC-6): the anaglyph's red is the left eye's, its green and
// blue the right eye's; side by side is twice the width, left then right; different sizes are refused.

#include "remote/stereo_pictures.hpp"
#include "test.hpp"

using nnh::tool::remote::RgbImage;
using nnh::tool::remote::make_anaglyph;
using nnh::tool::remote::make_side_by_side;

namespace {

RgbImage filled(int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    RgbImage i;
    i.width = static_cast<std::uint16_t>(w);
    i.height = static_cast<std::uint16_t>(h);
    for (int k = 0; k < w * h; ++k) i.rgb.insert(i.rgb.end(), {r, g, b});
    return i;
}

} // namespace

NNH_TEST(stereo_pictures_anaglyph_red_left_green_blue_right) {
    RgbImage left = filled(400, 240, 200, 10, 20), right = filled(400, 240, 30, 150, 250);
    left.rgb[3 * (5 * 400 + 7)] = 77; // one pixel of the left eye's red
    RgbImage out;
    CHECK(make_anaglyph(left, right, out).empty());
    CHECK(out.width == 400 && out.height == 240 && out.rgb.size() == 400u * 240u * 3u);
    CHECK(out.rgb[0] == 200 && out.rgb[1] == 150 && out.rgb[2] == 250);
    CHECK(out.rgb[3 * (5 * 400 + 7)] == 77 && out.rgb[3 * (5 * 400 + 7) + 1] == 150);
}

NNH_TEST(stereo_pictures_side_by_side_800_wide_halves) {
    const RgbImage left = filled(400, 240, 1, 2, 3), right = filled(400, 240, 4, 5, 6);
    RgbImage out;
    CHECK(make_side_by_side(left, right, out).empty());
    CHECK(out.width == 800 && out.height == 240 && out.rgb.size() == 800u * 240u * 3u);
    const auto px = [&](int x, int y) { return &out.rgb[3 * (static_cast<std::size_t>(y) * 800 + x)]; };
    CHECK(px(0, 0)[0] == 1 && px(399, 239)[2] == 3 && px(400, 0)[0] == 4 && px(799, 239)[1] == 5);
}

NNH_TEST(stereo_pictures_size_mismatch_refused) {
    const RgbImage a = filled(400, 240, 1, 1, 1), b = filled(320, 240, 1, 1, 1);
    RgbImage out = filled(2, 2, 9, 9, 9);
    CHECK(!make_anaglyph(a, b, out).empty() && out.width == 2);
    CHECK(!make_side_by_side(a, RgbImage{}, out).empty() && out.width == 2);
}
