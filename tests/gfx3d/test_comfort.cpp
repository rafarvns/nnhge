// Stereo comfort limits (spec 041 FR-9 – FR-11, T1.3, T1.4): no limit = make_eyes bit for bit; max_behind caps the
// separation; max_pop_out gives the comfort depth (the cut: each eye's near plane) and the fade pair before it;
// slider 0 is untouched; invalid limits are refused by set_camera.

#include <cmath>
#include <cstring>

#include "gfx3d/comfort.hpp"
#include "gfx3d/pass3d.hpp"
#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::Camera3D;
using nnh::Mat4;
using nnh::detail::Eyes;
using nnh::detail::make_eyes;
namespace gfx3d = nnh::gfx3d;

namespace {

bool same_bits(const Mat4& a, const Mat4& b) { return std::memcmp(a.m, b.m, sizeof a.m) == 0; }

bool same_eyes(const Eyes& a, const Eyes& b) {
    if (a.count != b.count) return false;
    for (int i = 0; i < a.count; ++i)
        if (!same_bits(a.eye[i].view, b.eye[i].view) || !same_bits(a.eye[i].projection, b.eye[i].projection) ||
            a.eye[i].offset != b.eye[i].offset)
            return false;
    return true;
}

/// make_eyes as spec 026 built it (the reference for "no limits, bit for bit").
Eyes reference_eyes(const Camera3D& c, float slider) {
    Eyes e;
    e.eye[0].view = nnh::detail::camera_view(c);
    e.eye[0].projection = nnh::detail::camera_projection(c);
    const float strength = c.stereo.strength > 0.0f ? c.stereo.strength : c.stereo.focal_distance / 20.0f;
    const float half = slider * strength * 0.5f;
    if (!(slider > 0.0f) || !c.stereo.enabled || c.projection != nnh::Projection::Perspective || !(half > 0.0f))
        return e;
    e.count = 2;
    e.eye[1] = e.eye[0];
    for (int i = 0; i < 2; ++i) {
        auto& v = e.eye[i];
        v.offset = i == 0 ? -half : half;
        v.view.m[12] = v.view.m[12] - v.offset;
        v.projection.m[8] = -(v.projection.m[0] * v.offset) / c.stereo.focal_distance;
    }
    return e;
}

/// The near plane of a perspective projection: m[14] / (m[10] − 1).
float near_of(const Mat4& p) { return p.m[14] / (p.m[10] - 1.0f); }

} // namespace

NNH_TEST(comfort_no_limits_make_eyes_bit_for_bit) {
    Camera3D cam;
    cam.position = {1, 2, 6};
    gfx3d::point_at(cam, {0, 0, 0});
    for (const float strength : {0.0f, 0.4f})
        for (const float slider : {0.0f, 0.3f, 1.0f}) {
            cam.stereo.strength = strength;
            CHECK(same_eyes(make_eyes(cam, slider), reference_eyes(cam, slider)));
        }
    cam.stereo.comfort_fade = 5; // the fade alone does nothing without a limit
    CHECK(same_eyes(make_eyes(cam, 1.0f), reference_eyes(cam, 1.0f)));
}

NNH_TEST(comfort_max_behind_caps_infinity) {
    Camera3D cam; // infinity at 10.39 px at slider 1
    cam.stereo.max_behind = 6;
    const float inf = gfx3d::parallax(cam, 1e9f, 1.0f);
    CHECK(inf <= 6.0f + 1e-3f && inf > 5.99f);
    cam.stereo.max_behind = 20; // above what the camera gives: no change
    CHECK(std::fabs(gfx3d::parallax(cam, 1e9f, 1.0f) - 10.3923f) < 2e-3f);
}

NNH_TEST(comfort_cap_scales_with_slider) {
    Camera3D cam;
    cam.stereo.max_behind = 6;
    // At slider 0.5 infinity is 5.2 px: under the cap, untouched; at 0.75 (7.8 px) capped to 6.
    CHECK(std::fabs(gfx3d::parallax(cam, 1e9f, 0.5f) - 5.19615f) < 2e-3f);
    CHECK(std::fabs(gfx3d::parallax(cam, 1e9f, 0.75f) - 6.0f) < 2e-3f);
    CHECK(make_eyes(cam, 0.5f).eye[1].offset == 0.0625f);
}

NNH_TEST(comfort_negative_or_nan_limit_asserts) {
    restart();
    CHECK(asserts_or_is_ignored([] {
        Camera3D bad;
        bad.stereo.max_pop_out = -1;
        gfx3d::set_camera(nnh::Screen::Top, bad);
    }));
    CHECK(asserts_or_is_ignored([] {
        Camera3D bad;
        bad.stereo.max_behind = NAN;
        gfx3d::set_camera(nnh::Screen::Top, bad);
    }));
    CHECK(asserts_or_is_ignored([] {
        Camera3D bad;
        bad.stereo.comfort_fade = -0.5f;
        gfx3d::set_camera(nnh::Screen::Top, bad);
    }));
    CHECK(gfx3d::camera(nnh::Screen::Top).stereo.max_pop_out == 0.0f);
    Camera3D good;
    good.stereo.max_pop_out = 8;
    gfx3d::set_camera(nnh::Screen::Top, good);
    CHECK(gfx3d::camera(nnh::Screen::Top).stereo.max_pop_out == 8.0f);
    nnh::shutdown();
}

NNH_TEST(comfort_depth_has_parallax_minus_limit) {
    Camera3D cam;
    cam.stereo.max_pop_out = 8;
    for (const float slider : {0.5f, 0.75f, 1.0f}) {
        const float d = gfx3d::comfort_depth(cam, slider);
        CHECK(d > cam.near_plane && d < cam.stereo.focal_distance);
        CHECK(std::fabs(gfx3d::parallax(cam, d, slider) + 8.0f) < 1e-3f);
        float expected = 0;
        CHECK(gfx3d::depth_at_parallax(cam, -8.0f, slider, expected) && std::fabs(expected - d) < d * 1e-5f);
    }
    CHECK(gfx3d::comfort_depth(cam, 1.0f) > gfx3d::comfort_depth(cam, 0.5f)); // more separation: the cut moves out
    cam.stereo.max_pop_out = 0;
    CHECK(gfx3d::comfort_depth(cam, 1.0f) == 0.0f);
}

NNH_TEST(comfort_fade_end_is_fade_milder) {
    Camera3D cam;
    cam.stereo.max_pop_out = 8; // comfort_fade 2: the fade ends where the parallax is −6
    const nnh::detail::ComfortPair c = nnh::detail::comfort_pair(cam, 1.0f);
    CHECK(c.cut == gfx3d::comfort_depth(cam, 1.0f) && c.full > c.cut);
    CHECK(std::fabs(gfx3d::parallax(cam, c.full, 1.0f) + 6.0f) < 1e-3f);
    cam.stereo.comfort_fade = 0; // no fade: the cut alone
    const nnh::detail::ComfortPair hard = nnh::detail::comfort_pair(cam, 1.0f);
    CHECK(hard.full == hard.cut && hard.cut > 0.0f);
}

NNH_TEST(comfort_fade_wider_than_limit_ends_at_focal) {
    Camera3D cam;
    cam.stereo.max_pop_out = 3;
    cam.stereo.comfort_fade = 5;
    const nnh::detail::ComfortPair c = nnh::detail::comfort_pair(cam, 1.0f);
    CHECK(c.full == cam.stereo.focal_distance && c.cut > 0.0f && c.cut < c.full);
}

NNH_TEST(comfort_eye_near_plane_is_comfort_depth) {
    Camera3D cam;
    cam.stereo.max_pop_out = 8;
    const Eyes e = make_eyes(cam, 1.0f);
    const float d = gfx3d::comfort_depth(cam, 1.0f);
    CHECK(e.count == 2);
    for (int i = 0; i < 2; ++i) CHECK(std::fabs(near_of(e.eye[i].projection) - d) < d * 1e-4f);
    // The separation is never changed by the front limit.
    CHECK(e.eye[1].offset == 0.125f && e.eye[0].offset == -0.125f);
    // Only the near plane moved: the off-axis shift and the field of view are the camera's.
    const Eyes plain = reference_eyes(Camera3D{}, 1.0f);
    CHECK(e.eye[0].projection.m[0] == plain.eye[0].projection.m[0] &&
          e.eye[0].projection.m[8] == plain.eye[0].projection.m[8] &&
          e.eye[0].projection.m[5] == plain.eye[0].projection.m[5]);
}

NNH_TEST(comfort_slider_0_no_comfort) {
    Camera3D cam;
    cam.stereo.max_pop_out = 8;
    cam.stereo.max_behind = 4;
    CHECK(gfx3d::comfort_depth(cam, 0.0f) == 0.0f);
    CHECK(same_eyes(make_eyes(cam, 0.0f), reference_eyes(cam, 0.0f)));
    CHECK(nnh::detail::comfort_pair(cam, 0.0f).cut == 0.0f);
}

NNH_TEST(comfort_nearer_than_near_plane_is_0) {
    Camera3D cam;
    cam.near_plane = 2;
    cam.stereo.max_pop_out = 30; // the parallax at 2 units is about −15.6 px: the limit is never reached
    CHECK(gfx3d::comfort_depth(cam, 1.0f) == 0.0f && nnh::detail::comfort_pair(cam, 1.0f).cut == 0.0f);
    CHECK(same_eyes(make_eyes(cam, 1.0f), reference_eyes(cam, 1.0f)));
}
