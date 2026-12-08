// 2D at a stereo depth, the pure parts (spec 041 FR-8, FR-9, T1.5): the whole-pixel split of a parallax between the
// eyes (Q3: halves away from zero, the right eye takes the odd pixel), an item's parallax (its own or its layer's,
// × slider, clamped by the comfort limits) and the move of a 2D item.

#include <cmath>

#include "gfx/stereo_shift.hpp"
#include "nnh/stereo.hpp"
#include "test.hpp"

using nnh::stereo::eye_shift;
using nnh::stereo::EyeShift;
namespace detail = nnh::detail;

namespace {

bool is(EyeShift s, int left, int right) { return s.left == left && s.right == right; }

detail::Shift2D frame(float slider, float front = 0, float back = 0) {
    detail::Shift2D s;
    s.slider = slider;
    s.front = front;
    s.back = back;
    return s;
}

} // namespace

NNH_TEST(stereo_shift_odd_parallax_right_eye_takes_pixel) {
    CHECK(is(eye_shift(5.0f), -2, 3) && is(eye_shift(-5.0f), 3, -2));
    CHECK(is(eye_shift(1.0f), 0, 1) && is(eye_shift(-1.0f), 1, 0));
    CHECK(is(eye_shift(6.0f), -3, 3) && is(eye_shift(-6.0f), 3, -3) && is(eye_shift(0.0f), 0, 0));
}

NNH_TEST(stereo_shift_separation_is_rounded_parallax) {
    for (float p = -40.0f; p <= 40.0f; p += 0.25f) {
        const EyeShift s = eye_shift(p);
        const float rounded = p >= 0 ? std::floor(p + 0.5f) : -std::floor(-p + 0.5f);
        CHECK(static_cast<float>(s.right - s.left) == rounded);
        CHECK(s.left + s.right == 0 || s.left + s.right == 1); // centred within half a pixel, odd ones to the right
    }
}

NNH_TEST(stereo_shift_halves_away_from_zero) {
    CHECK(is(eye_shift(0.5f), 0, 1) && is(eye_shift(-0.5f), 1, 0));
    CHECK(is(eye_shift(2.49f), -1, 1) && is(eye_shift(2.5f), -1, 2) && is(eye_shift(-2.5f), 2, -1));
    CHECK(is(eye_shift(0.49f), 0, 0) && is(eye_shift(NAN), 0, 0) && is(eye_shift(INFINITY), 0, 0));
}

NNH_TEST(stereo_shift_clamped_to_front_and_back) {
    detail::Shift2D s = frame(1.0f, 8.0f, 6.0f);
    s.layers[3] = -20.0f;
    s.layers[4] = 10.0f;
    s.layers[5] = -5.0f;
    CHECK(detail::item_parallax(s, detail::kLayerParallax, 3) == -8.0f);
    CHECK(detail::item_parallax(s, detail::kLayerParallax, 4) == 6.0f);
    CHECK(detail::item_parallax(s, detail::kLayerParallax, 5) == -5.0f);
    // An item's own parallax (1/16 px, at slider 1) is scaled by the slider and clamped too.
    CHECK(detail::item_parallax(s, detail::encode_parallax(-12.5f), 0) == -8.0f);
    s.slider = 0.5f;
    CHECK(detail::item_parallax(s, detail::encode_parallax(-12.5f), 0) == -6.25f);
    const detail::Shift2D no_limits = frame(1.0f);
    CHECK(detail::item_parallax(no_limits, detail::encode_parallax(-30.0f), 0) == -30.0f);
}

NNH_TEST(stereo_shift_encode_rounds_to_sixteenths_and_clamps) {
    CHECK(detail::encode_parallax(-3.0f) == -48 && detail::encode_parallax(0.03f) == 0);
    CHECK(detail::encode_parallax(1000.0f) == 255 * 16 && detail::encode_parallax(-1000.0f) == -255 * 16);
    CHECK(detail::encode_parallax(NAN) == 0);
}

NNH_TEST(stereo_shift_moves_items_and_line_ends) {
    nnh::platform::DrawItem2D sprite;
    sprite.x = 10, sprite.w = 16;
    detail::move_item(sprite, -3);
    CHECK(sprite.x == 7.0f && sprite.w == 16.0f);
    nnh::platform::DrawItem2D line;
    line.kind = nnh::platform::DrawItem2D::Kind::Line;
    line.x = 10, line.w = 50;
    detail::move_item(line, 2);
    CHECK(line.x == 12.0f && line.w == 52.0f);
}
