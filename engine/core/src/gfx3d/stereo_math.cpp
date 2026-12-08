// The numbers of stereo (nnh/gfx3d.hpp, spec 041 FR-1 – FR-4, D67): pure functions of a camera, the same bits
// everywhere, no init() needed. parallax() runs the per-eye projections (make_eyes) of the view-axis point exactly as
// to_screen() does, so the two agree bit for bit; its inverse and the helpers use the closed form (comfort.hpp).
// -ffp-contract=off.

#include <bit>
#include <cstdint>

#include "gfx3d/comfort.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d/pass3d.hpp"
#include "nnh/assert.hpp"

namespace nnh::gfx3d {
namespace {

constexpr float kWidth = 400.0f, kHeight = 240.0f;

float clamp_slider(float s) { return s > 1.0f ? 1.0f : s; }

bool finite_positive(float f) {
    return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u && f > 0.0f;
}

} // namespace

float view_depth(const Camera3D& camera, Vec3 world_point) {
    if (!detail::camera_valid(camera)) return 0.0f;
    return -transform_point(detail::camera_view(camera), world_point).z;
}

float parallax(const Camera3D& camera, float depth, float slider) {
    if (!detail::camera_valid(camera) || !(depth > 0.0f)) return 0.0f;
    const detail::Eyes eyes = detail::make_eyes(camera, clamp_slider(slider));
    if (eyes.count != 2) return 0.0f;
    float x[2];
    for (int i = 0; i < 2; ++i) { // the point (0, 0, −depth) of the centre view in each eye: x = −offset
        const detail::EyeView& e = eyes.eye[i];
        const Vec4 c = e.projection * Vec4{-e.offset, 0, -depth, 1};
        x[i] = (c.x / c.w + 1.0f) * (0.5f * kWidth);
    }
    return x[1] - x[0];
}

bool depth_at_parallax(const Camera3D& camera, float pixels, float slider, float& depth) {
    if (!detail::camera_valid(camera)) return false;
    const detail::StereoFrame f = detail::stereo_frame(camera, clamp_slider(slider));
    if (!f.stereo || !(pixels < detail::frame_infinity(f))) return false;
    const float inv = 1.0f / f.focal - pixels / (f.k * f.sep);
    if (!(inv > 0.0f)) return false;
    depth = 1.0f / inv;
    return true;
}

float pixels_per_unit(const Camera3D& camera, float depth) {
    if (!detail::camera_valid(camera)) return 0.0f;
    if (camera.projection == Projection::Orthographic) return kHeight / camera.ortho_height;
    return depth > 0.0f ? detail::stereo_k(camera) / depth : 0.0f;
}

Vec2 visible_size(const Camera3D& camera, float depth) {
    const float ppu = pixels_per_unit(camera, depth);
    return ppu > 0.0f ? Vec2{kWidth / ppu, kHeight / ppu} : Vec2{};
}

void set_stereo_intent(Camera3D& camera, float screen_depth, float max_infinity_pixels) {
    if (!finite_positive(screen_depth) || !finite_positive(max_infinity_pixels) ||
        camera.projection != Projection::Perspective || !detail::camera_valid(camera)) {
        NNH_ASSERT(false, "gfx3d::set_stereo_intent(%g, %g): a perspective camera and values > 0",
                   static_cast<double>(screen_depth), static_cast<double>(max_infinity_pixels));
        return;
    }
    camera.stereo.focal_distance = screen_depth;
    camera.stereo.strength = max_infinity_pixels * screen_depth / detail::stereo_k(camera);
}

float comfort_depth(const Camera3D& camera, float slider) {
    if (!detail::camera_valid(camera)) return 0.0f;
    return detail::comfort_pair(camera, clamp_slider(slider)).cut;
}

} // namespace nnh::gfx3d
