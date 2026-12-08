// The numbers of stereo (spec 041 FR-1 – FR-4, T1.1, T1.2): the parallax of a depth equals the per-eye to_screen
// difference on the view axis bit for bit, its inverse round-trips, the camera helpers match to_screen, the intent
// helper puts infinity where it is asked. Pure: no nnh::init().

#include <cmath>
#include <cstring>

#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::Camera3D;
using nnh::Eye;
using nnh::Vec3;
namespace gfx3d = nnh::gfx3d;

namespace {

/// to_screen's separation of the point `depth` ahead of a camera at the origin looking down −z (exact view space).
float eye_difference(const Camera3D& cam, float depth, float slider) {
    const Vec3 p{0, 0, -depth};
    return gfx3d::to_screen(cam, p, Eye::Right, slider).pixel.x - gfx3d::to_screen(cam, p, Eye::Left, slider).pixel.x;
}

bool same_bits(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }

Camera3D origin_camera(float fov_degrees, float focal, float strength) {
    Camera3D cam;
    cam.position = {0, 0, 0};
    cam.fov_y = fov_degrees * 0.01745329252f;
    cam.far_plane = 2000;
    cam.stereo.focal_distance = focal;
    cam.stereo.strength = strength;
    return cam;
}

} // namespace

NNH_TEST(stereo_math_parallax_equals_eye_difference_grid) {
    int checked = 0, exact = 0;
    for (const float fov : {40.0f, 60.0f, 90.0f})
        for (const float focal : {2.0f, 5.0f, 12.0f})
            for (const float strength : {0.0f, 0.3f})
                for (const float slider : {0.0f, 0.25f, 0.5f, 1.0f})
                    for (const float depth : {0.5f, 1.0f, 2.0f, 4.7f, 12.0f, 50.0f, 1000.0f}) {
                        const Camera3D cam = origin_camera(fov, focal, strength);
                        const float p = gfx3d::parallax(cam, depth, slider);
                        ++checked;
                        exact += same_bits(p, eye_difference(cam, depth, slider)) ? 1 : 0;
                    }
    CHECK(checked == 504 && exact == checked);
}

NNH_TEST(stereo_math_parallax_zero_on_focal_plane) {
    const Camera3D cam = origin_camera(60, 5, 0);
    CHECK(std::fabs(gfx3d::parallax(cam, 5.0f, 1.0f)) < 1e-4f);
    CHECK(gfx3d::parallax(cam, 2.0f, 1.0f) < -1.0f && gfx3d::parallax(cam, 20.0f, 1.0f) > 1.0f);
    // Halving the slider halves the separation.
    CHECK(std::fabs(gfx3d::parallax(cam, 20.0f, 0.5f) * 2.0f - gfx3d::parallax(cam, 20.0f, 1.0f)) < 1e-4f);
}

NNH_TEST(stereo_math_parallax_zero_in_one_picture_frames) {
    Camera3D cam = origin_camera(60, 5, 0);
    CHECK(gfx3d::parallax(cam, 20.0f, 0.0f) == 0.0f);
    cam.stereo.enabled = false;
    CHECK(gfx3d::parallax(cam, 20.0f, 1.0f) == 0.0f);
    cam.stereo.enabled = true;
    cam.projection = nnh::Projection::Orthographic;
    CHECK(gfx3d::parallax(cam, 20.0f, 1.0f) == 0.0f);
    cam.projection = nnh::Projection::Perspective;
    CHECK(gfx3d::parallax(cam, 0.0f, 1.0f) == 0.0f && gfx3d::parallax(cam, -3.0f, 1.0f) == 0.0f);
}

NNH_TEST(stereo_math_infinity_at_defaults_is_10_39) {
    // Defaults (focal 5, strength focal / 20, 60°) at slider 1: K e / f = (120 / tan 30°) × 0.25 / 5 = 10.3923 px.
    const Camera3D cam;
    const float inf = gfx3d::parallax(cam, 1e9f, 1.0f);
    CHECK(std::fabs(inf - 10.3923f) < 2e-3f);
    float depth = 0;
    CHECK(!gfx3d::depth_at_parallax(cam, 10.3924f, 1.0f, depth) && depth == 0.0f);
    CHECK(gfx3d::depth_at_parallax(cam, 10.0f, 1.0f, depth) && depth > 100.0f);
}

NNH_TEST(stereo_math_depth_round_trip) {
    // The pixel values carry ~1e-5 px of rounding (they are near 200); far depths amplify it by d² / (K e), so far
    // ones are compared in pixels.
    for (const float slider : {0.25f, 0.5f, 1.0f})
        for (const float d : {0.4f, 1.0f, 3.0f, 5.0f, 9.0f, 40.0f, 300.0f}) {
            const Camera3D cam = origin_camera(60, 5, 0);
            float back = -1;
            const float p = gfx3d::parallax(cam, d, slider);
            CHECK(gfx3d::depth_at_parallax(cam, p, slider, back));
            if (d <= 40.0f) CHECK(std::fabs(back - d) <= d * 1e-4f);
            CHECK(std::fabs(gfx3d::parallax(cam, back, slider) - p) < 1e-4f);
        }
}

NNH_TEST(stereo_math_beyond_infinity_is_none) {
    const Camera3D cam;
    float depth = 7;
    CHECK(!gfx3d::depth_at_parallax(cam, 11.0f, 1.0f, depth) && depth == 7.0f);
    CHECK(!gfx3d::depth_at_parallax(cam, 500.0f, 1.0f, depth) && depth == 7.0f);
    CHECK(gfx3d::depth_at_parallax(cam, -40.0f, 1.0f, depth) && depth > 0.0f && depth < 1.5f);
}

NNH_TEST(stereo_math_none_when_mono_or_ortho) {
    Camera3D cam;
    float depth = 3;
    CHECK(!gfx3d::depth_at_parallax(cam, -2.0f, 0.0f, depth) && depth == 3.0f);
    cam.projection = nnh::Projection::Orthographic;
    CHECK(!gfx3d::depth_at_parallax(cam, -2.0f, 1.0f, depth) && depth == 3.0f);
}

NNH_TEST(stereo_math_visible_edges_match_to_screen) {
    Camera3D cam;
    cam.position = {1, 2, 8};
    gfx3d::point_at(cam, {0, 0, 0});
    const Vec3 ahead = nnh::transform_direction(nnh::to_mat4(cam.rotation), {0, 0, -1});
    const Vec3 right = nnh::transform_direction(nnh::to_mat4(cam.rotation), {1, 0, 0});
    const Vec3 up = nnh::transform_direction(nnh::to_mat4(cam.rotation), {0, 1, 0});
    for (const float d : {1.0f, 4.0f, 9.5f}) {
        const nnh::Vec2 size = gfx3d::visible_size(cam, d);
        const Vec3 centre = cam.position + ahead * d;
        const nnh::ScreenPoint r = gfx3d::to_screen(cam, centre + right * (size.x * 0.5f));
        const nnh::ScreenPoint t = gfx3d::to_screen(cam, centre + up * (size.y * 0.5f));
        CHECK(std::fabs(r.pixel.x - 400.0f) < 1.0f / 64 && std::fabs(t.pixel.y) < 1.0f / 64);
        CHECK(std::fabs(gfx3d::view_depth(cam, centre) - d) < 1e-4f);
        CHECK(gfx3d::view_depth(cam, centre) == gfx3d::to_screen(cam, centre).depth);
        CHECK(std::fabs(gfx3d::pixels_per_unit(cam, d) * size.x - 400.0f) < 1e-3f);
    }
}

NNH_TEST(stereo_math_ortho_pixels_per_unit) {
    Camera3D cam;
    cam.projection = nnh::Projection::Orthographic;
    cam.ortho_height = 12;
    CHECK(gfx3d::pixels_per_unit(cam, 3.0f) == 20.0f && gfx3d::pixels_per_unit(cam, 300.0f) == 20.0f);
    CHECK(gfx3d::visible_size(cam, 1.0f).x == 20.0f && gfx3d::visible_size(cam, 1.0f).y == 12.0f);
    Camera3D persp;
    CHECK(gfx3d::pixels_per_unit(persp, 0.0f) == 0.0f && gfx3d::visible_size(persp, -1.0f).x == 0.0f);
}

NNH_TEST(stereo_math_intent_6_at_screen_infinity_at_most_8) {
    Camera3D cam = origin_camera(60, 5, 0);
    gfx3d::set_stereo_intent(cam, 6.0f, 8.0f);
    CHECK(cam.stereo.focal_distance == 6.0f);
    CHECK(std::fabs(gfx3d::parallax(cam, 6.0f, 1.0f)) < 1e-4f);
    const float far = gfx3d::parallax(cam, 1e6f, 1.0f);
    CHECK(far <= 8.0f + 1e-3f && far > 7.99f);
}

NNH_TEST(stereo_math_intent_invalid_asserts_and_keeps_camera) {
    restart();
    static Camera3D cam;
    cam = Camera3D{};
    CHECK(asserts_or_is_ignored([] { gfx3d::set_stereo_intent(cam, 0.0f, 8.0f); }));
    CHECK(asserts_or_is_ignored([] { gfx3d::set_stereo_intent(cam, 6.0f, -1.0f); }));
    CHECK(asserts_or_is_ignored([] { gfx3d::set_stereo_intent(cam, NAN, 8.0f); }));
    CHECK(asserts_or_is_ignored([] {
        cam.projection = nnh::Projection::Orthographic;
        gfx3d::set_stereo_intent(cam, 6.0f, 8.0f);
    }));
    CHECK(cam.stereo.focal_distance == 5.0f && cam.stereo.strength == 0.0f);
    nnh::shutdown();
}
