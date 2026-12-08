// Stereo comfort (comfort.hpp, spec 041 D67). -ffp-contract=off: the same bits everywhere.

#include "gfx3d/comfort.hpp"

#include <bit>
#include <cstdint>

#include "gfx3d/gfx3d_state.hpp"

namespace nnh::detail {
namespace {

bool finite(float f) { return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u; }

bool two_pictures(const Camera3D& c, float slider) {
    return slider > 0.0f && c.stereo.enabled && c.projection == Projection::Perspective;
}

} // namespace

float stereo_k(const Camera3D& c) { return camera_projection(c).m[0] * 200.0f; }

float stereo_separation(const Camera3D& c, float slider) {
    if (!two_pictures(c, slider)) return 0.0f;
    const float strength = c.stereo.strength > 0.0f ? c.stereo.strength : c.stereo.focal_distance / 20.0f;
    float e = slider * strength;
    if (c.stereo.max_behind > 0.0f) {
        const float cap = c.stereo.max_behind * c.stereo.focal_distance / stereo_k(c);
        if (e > cap) e = cap;
    }
    return e > 0.0f ? e : 0.0f;
}

ComfortPair comfort_pair(const Camera3D& c, float slider) {
    const float limit = c.stereo.max_pop_out;
    if (!(limit > 0.0f)) return {};
    const float e = stereo_separation(c, slider);
    if (!(e > 0.0f)) return {};
    const float ke = stereo_k(c) * e, inv_f = 1.0f / c.stereo.focal_distance;
    const float cut = 1.0f / (inv_f + limit / ke);
    if (!(cut > c.near_plane)) return {};
    const float milder = limit - c.stereo.comfort_fade;
    const float full = milder > 0.0f ? 1.0f / (inv_f + milder / ke) : c.stereo.focal_distance;
    return {cut, full > cut ? full : cut};
}

bool comfort_limits_valid(const StereoSettings& s) {
    return finite(s.max_pop_out) && finite(s.max_behind) && finite(s.comfort_fade) && s.max_pop_out >= 0.0f &&
           s.max_behind >= 0.0f && s.comfort_fade >= 0.0f;
}

StereoFrame stereo_frame(const Camera3D& c, float slider) {
    StereoFrame f;
    f.sep = stereo_separation(c, slider);
    f.stereo = f.sep > 0.0f;
    if (!f.stereo) return f;
    f.k = stereo_k(c);
    f.focal = c.stereo.focal_distance;
    return f;
}

float frame_parallax(const StereoFrame& f, float depth) {
    if (!f.stereo || !(depth > 0.0f)) return 0.0f;
    return f.k * f.sep * (1.0f / f.focal - 1.0f / depth);
}

float frame_infinity(const StereoFrame& f) { return f.stereo ? f.k * f.sep / f.focal : 0.0f; }

} // namespace nnh::detail
