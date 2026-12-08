// 2D at a stereo depth, the pure parts (stereo_shift.hpp, nnh/stereo.hpp eye_shift; spec 041 D66, Q3).
// -ffp-contract=off: the same pixels everywhere.

#include "gfx/stereo_shift.hpp"

#include <bit>

#include "nnh/stereo.hpp"

namespace nnh {
namespace {

bool finite(float f) { return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u; }

/// Rounds half away from zero to a whole number within ±32767.
int round_away(float v) {
    if (!finite(v)) return 0;
    if (v > 32767.0f) return 32767;
    if (v < -32767.0f) return -32767;
    return static_cast<int>(v >= 0.0f ? v + 0.5f : v - 0.5f);
}

} // namespace

stereo::EyeShift stereo::eye_shift(float parallax) {
    const int p = round_away(parallax);
    const int half = p >= 0 ? p / 2 : -((-p + 1) / 2); // floor(p / 2)
    return {-half, p - half};
}

namespace detail {

std::int16_t encode_parallax(float pixels) {
    if (!finite(pixels)) return 0;
    const float limit = stereo::kMaxParallax;
    const float v = pixels > limit ? limit : (pixels < -limit ? -limit : pixels);
    return static_cast<std::int16_t>(round_away(v * kParallaxUnit));
}

float item_parallax(const Shift2D& f, std::int16_t own, int layer) {
    float p = own == kLayerParallax ? f.layers[layer & 15] : static_cast<float>(own) / kParallaxUnit * f.slider;
    if (f.front > 0.0f && p < -f.front) p = -f.front;
    if (f.back > 0.0f && p > f.back) p = f.back;
    return p;
}

void move_item(platform::DrawItem2D& item, int dx) {
    const float d = static_cast<float>(dx);
    item.x += d;
    if (item.kind == platform::DrawItem2D::Kind::Line) item.w += d;
}

bool shift_items_left(const Shift2D& f, platform::DrawItem2D* items, std::int16_t* parallax, int count) {
    bool moved = false;
    for (int i = 0; i < count; ++i) {
        const stereo::EyeShift s = stereo::eye_shift(item_parallax(f, parallax[i], items[i].layer));
        if (s.left != 0) move_item(items[i], s.left);
        parallax[i] = static_cast<std::int16_t>(s.right - s.left);
        moved = moved || s.left != 0 || s.right != 0;
    }
    return moved;
}

void shift_items_right(platform::DrawItem2D* items, const std::int16_t* delta, int count) {
    for (int i = 0; i < count; ++i)
        if (delta[i] != 0) move_item(items[i], delta[i]);
}

} // namespace detail
} // namespace nnh
