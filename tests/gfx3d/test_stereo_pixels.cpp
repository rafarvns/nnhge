// The comfort limit in the 3D pass (spec 041 FR-9 – FR-11, T3.1, T3.2; AC-4) through core and the fake platform's
// rasteriser: draws that the comfort fade can bite turn blended with the comfort pair, background draws keep none, a
// sphere moved towards the camera never shows a pixel nearer than the comfort depth nor reads past the limit, slider 0
// is the picture without a limit, max_behind keeps far objects, a large triangle is cut at the comfort depth.

#include <cstring>

#include "gfx3d/comfort.hpp"
#include "gfx3d_fixture.hpp"
#include "presentation_fixture.hpp"

using namespace gfx3d_test;
using namespace presentation_test;
using nnh::Camera3D;
using nnh::DrawGroup3D;
using nnh::Screen;

namespace {

/// The camera at (0, 0, 5) looking down −z (the default) with the comfort limit.
void limit_camera(float max_pop_out, float max_behind = 0) {
    Camera3D cam;
    cam.stereo.max_pop_out = max_pop_out;
    cam.stereo.max_behind = max_behind;
    nnh::gfx3d::set_camera(Screen::Top, cam);
}

bool any_red(std::uint8_t eye) {
    for (int y = 0; y < 240; y += 2)
        for (int x = 0; x < 400; x += 2) {
            const nnh::Color c = fake::pixel_3d(eye, x, y);
            if (c.r > 8) return true;
        }
    return false;
}

/// Field by field (the struct's padding bytes are not part of the draw).
bool same_draw(const nnh::platform::Draw3D& a, const nnh::platform::Draw3D& b) {
    return a.mesh == b.mesh && a.first_index == b.first_index && a.index_count == b.index_count &&
           std::memcmp(a.model_view, b.model_view, sizeof a.model_view) == 0 &&
           std::memcmp(a.normal, b.normal, sizeof a.normal) == 0 && a.material.alpha == b.material.alpha &&
           std::memcmp(a.material.base, b.material.base, sizeof a.material.base) == 0 && a.depth == b.depth &&
           std::memcmp(a.fade, b.fade, sizeof a.fade) == 0;
}

const nnh::Material3D kRed{.base_color = {255, 0, 0, 255}, .lit = false};

} // namespace

NNH_TEST(stereo_pixels_draw_turns_blended_only_when_bitten) {
    restart_pixels(1.0f);
    g_a = cube(0.5f);
    next_frame();
    limit_camera(8);
    const float cut = nnh::gfx3d::comfort_depth(nnh::gfx3d::camera(Screen::Top), 1.0f);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 5 - 10.0f}), {.material = &kRed}); // far: untouched
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 5 - (cut + 0.3f)}), {.material = &kRed}); // the fade bites
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 4);
    // Opaque parts first (the far cube), then blended ones: the near cube, with the comfort pair (0 at the cut).
    CHECK(d[0]->fade[0] == 0 && d[0]->fade[1] == 1 && d[0]->material.alpha == 0);
    CHECK(d[1]->fade[0] != 0 && d[1]->material.alpha == 2);
    CHECK(std::fabs(-cut * d[1]->fade[0] + d[1]->fade[1]) < 1e-4f); // the factor is 0 at the cut (view z = −cut)
    release();
}

NNH_TEST(stereo_pixels_background_unaffected) {
    restart_pixels(1.0f);
    g_a = cube(0.5f);
    next_frame();
    limit_camera(8);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -1.0f}), {.material = &kRed, .group = DrawGroup3D::Background});
    next_frame();
    const nnh::platform::Draw3D* d[2];
    CHECK(last_draws(d, 2) == 2 && d[0]->fade[0] == 0 && d[0]->fade[1] == 1 && d[0]->material.alpha == 0);
    release();
}

NNH_TEST(stereo_pixels_no_limit_order_unchanged) {
    // max_pop_out 0 with any comfort_fade: the same platform draws as a camera without spec 041's settings.
    nnh::platform::Draw3D before[6];
    restart_pixels(1.0f);
    g_a = cube(0.5f);
    next_frame();
    for (int run = 0; run < 2; ++run) {
        Camera3D cam;
        cam.stereo.comfort_fade = run == 0 ? 2.0f : 7.0f;
        nnh::gfx3d::set_camera(Screen::Top, cam);
        nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 3.5f}), {.material = &kRed});
        nnh::gfx3d::draw(Screen::Top, g_a, at({1, 0, -4}), {.material = &kRed, .near_fade = 1});
        nnh::gfx3d::draw(Screen::Top, g_a, at({-1, 0, 0}), {.material = &kRed});
        next_frame();
        const nnh::platform::Draw3D* d[6];
        CHECK(last_draws(d, 6) == 6);
        for (int i = 0; i < 6; ++i) {
            if (run == 0) before[i] = *d[i];
            else CHECK(same_draw(before[i], *d[i]));
        }
    }
    release();
}

NNH_TEST(stereo_pixels_sphere_steps_never_nearer_than_comfort) {
    for (const float slider : {1.0f, 0.5f}) {
        restart_pixels(slider);
        g_a = sphere(0.25f);
        next_frame();
        limit_camera(8);
        const Camera3D cam = nnh::gfx3d::camera(Screen::Top);
        const nnh::detail::ComfortPair c = nnh::detail::comfort_pair(cam, slider);
        CHECK(c.cut > 0.5f && c.full > c.cut);
        int hidden = 0, whole = 0;
        for (float depth = 8.0f; depth > 0.3f; depth -= 0.25f) {
            nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 5 - depth}), {.material = &kRed});
            next_frame();
            const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
            if constexpr (nnh::build::kDevToolsEnabled) CHECK(r.stereo && r.nearest >= -8.0f - 1e-3f);
            if (depth + 0.25f < c.cut) { // wholly nearer than the cut: nothing of it in either eye
                CHECK(!any_red(0) && !any_red(1));
                ++hidden;
            }
            if (depth - 0.25f > c.full + 0.05f) { // wholly beyond the fade: drawn whole
                CHECK(fake::pixel_3d(0, 200, 120).r == 255 || fake::pixel_3d(1, 200, 120).r == 255);
                ++whole;
            }
        }
        CHECK(hidden > 0 && whole > 0);
        release();
    }
}

NNH_TEST(stereo_pixels_slider_0_frames_equal_with_and_without_limit) {
    static nnh::Color pictures[2][240][400];
    for (int run = 0; run < 2; ++run) {
        restart_pixels(1.0f);
        fake::set_stereo_slider(0.0f);
        g_a = sphere(0.6f);
        next_frame();
        limit_camera(run == 0 ? 0.0f : 4.0f, run == 0 ? 0.0f : 3.0f);
        nnh::gfx3d::draw(Screen::Top, g_a, at({0.3f, 0, 3.6f}), {.material = &kRed}); // 1.4 units ahead
        nnh::gfx3d::draw(Screen::Top, g_a, at({-1, 0.5f, -30}), {.material = &kRed});
        next_frame();
        for (int y = 0; y < 240; ++y)
            for (int x = 0; x < 400; ++x) pictures[run][y][x] = fake::pixel_3d(x, y);
        release();
    }
    CHECK(std::memcmp(pictures[0], pictures[1], sizeof pictures[0]) == 0);
}

NNH_TEST(stereo_pixels_far_object_within_max_behind) {
    restart_pixels(1.0f);
    g_a = cube(4.0f);
    next_frame();
    limit_camera(0, 6);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -75}), {.material = &kRed}); // 80 ahead
    next_frame();
    const float separation = red_centre_x(1, 120) - red_centre_x(0, 120);
    CHECK(separation > 4.5f && separation <= 6.5f);
    if constexpr (nnh::build::kDevToolsEnabled) CHECK(nnh::gfx3d::stereo_readout().farthest <= 6.0f + 1e-3f);
    release();
}

NNH_TEST(stereo_pixels_large_triangle_cut_at_comfort_depth) {
    restart_pixels(1.0f);
    g_a = plane(40, 1); // one quad: its per-vertex fade can't reach 0 inside, the cut does
    next_frame();
    limit_camera(8);
    const Camera3D cam = nnh::gfx3d::camera(Screen::Top);
    const float cut = nnh::gfx3d::comfort_depth(cam, 1.0f);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, -0.4f, 5 - 20.0f}), {.material = &kRed}); // a floor from the camera on
    next_frame();
    for (int eye = 0; eye < 2; ++eye) {
        const nnh::Eye e = eye == 0 ? nnh::Eye::Left : nnh::Eye::Right;
        for (const float d : {cut * 0.6f, cut * 0.9f}) { // nearer than the cut: not drawn
            const nnh::ScreenPoint p = nnh::gfx3d::to_screen(cam, {0, -0.4f, 5 - d}, e, 1.0f);
            const std::uint8_t e8 = static_cast<std::uint8_t>(eye);
            if (p.pixel.y < 239.0f) CHECK(fake::pixel_3d(e8, int(p.pixel.x), int(p.pixel.y)).r == 0);
        }
        const nnh::ScreenPoint far = nnh::gfx3d::to_screen(cam, {0, -0.4f, 5 - 15.0f}, e, 1.0f);
        CHECK(fake::pixel_3d(static_cast<std::uint8_t>(eye), int(far.pixel.x), int(far.pixel.y)).r > 0);
    }
    release();
}
