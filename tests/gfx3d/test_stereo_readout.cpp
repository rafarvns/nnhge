// The stereo readout (spec 041 FR-12 – FR-14, T4.1, T4.2; AC-5): extremes and draw indices from spheres, background
// draws at infinity, a sphere through the cut read at the cut, HUD zones and the count of frames past a threshold; then
// the wiring: the readout after a frame on the fake platform, the overlay line, misuse, and zeros in Release.

#include <cmath>
#include <cstring>

#include "gfx3d/stereo_readout.hpp"
#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::Camera3D;
using nnh::Screen;
using nnh::Vec3;
namespace detail = nnh::detail;

namespace {

bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) < e; }

detail::ReadoutView view(float max_pop_out = 0) {
    Camera3D cam;
    cam.stereo.max_pop_out = max_pop_out;
    return detail::readout_view(cam, 1.0f);
}

nnh::Mesh g_cube;

} // namespace

NNH_TEST(stereo_readout_extremes_and_draw_indices) {
    const detail::ReadoutView v = view();
    const detail::ReadoutZones none;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, none, {0, 0, -5}, 0.1f, false, 0);
    detail::readout_add(f, v, none, {0, 0, -2}, 0.1f, false, 1);
    detail::readout_add(f, v, none, {0, 0, -20}, 1.0f, false, 2);
    nnh::StereoReadout r;
    detail::readout_end(f, none, r);
    CHECK(r.stereo && r.nearest_draw == 1 && r.farthest_draw == 2);
    CHECK(near(r.nearest, detail::frame_parallax(v.frame, 1.9f)));
    CHECK(near(r.farthest, detail::frame_parallax(v.frame, 21)));
    CHECK(r.nearest < -10.0f && r.farthest > 7.5f && !r.under_zone && r.zone_draw == -1 && r.frames == 1);
}

NNH_TEST(stereo_readout_background_at_infinity) {
    const detail::ReadoutView v = view();
    const detail::ReadoutZones none;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, none, {0, 0, -20}, 1.0f, false, 0);
    detail::readout_add(f, v, none, {0, 0, -1}, 0.5f, true, 1); // near in its scaled space, at infinity in the picture
    nnh::StereoReadout r;
    detail::readout_end(f, none, r);
    CHECK(r.farthest_draw == 1 && near(r.farthest, 10.3923f, 2e-3f) && r.nearest_draw == 0);
}

NNH_TEST(stereo_readout_sphere_through_cut_reported_at_cut) {
    const detail::ReadoutView v = view(8);
    const detail::ReadoutZones none;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, none, {0, 0, -(v.cut - 0.6f)}, 0.5f, false, 5); // wholly nearer: not drawn, not read
    detail::readout_add(f, v, none, {0, 0, -v.cut}, 0.5f, false, 4);
    nnh::StereoReadout r;
    detail::readout_end(f, none, r);
    CHECK(r.nearest_draw == 4 && r.farthest_draw == 4 && near(r.nearest, -8.0f)); // review M8: draw 5 first
}

// Review (2026-12-08): each eye sees a sphere in front of the screen moved by half its parallax, so the zone test
// widens the centre camera's rectangle by that much: a sphere just beside a zone in the centre picture is under it in
// one eye.
NNH_TEST(stereo_readout_zone_counts_what_either_eye_sees) {
    const detail::ReadoutView v = view();
    const float depth = 2.5f, radius = 0.05f, near_d = depth - radius;
    const float half = -detail::frame_parallax(v.frame, near_d) * 0.5f; // about 5.4 px
    const float r_px = radius * v.p5 * 120.0f / near_d;
    detail::ReadoutZones zones;
    zones.rects[0] = {190, 110, 20, 20};
    zones.count = 1;
    const float px = 210.0f + r_px + 0.5f * half; // the centre picture's rectangle starts half a parallax past the zone
    const float x = (px / 200.0f - 1.0f) * depth / v.p0;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, zones, {x, 0, -depth}, radius, false, 0);
    nnh::StereoReadout r;
    detail::readout_end(f, zones, r);
    CHECK(half > 4.0f && r.under_zone && r.zone_draw == 0);
    detail::ReadoutFrame g; // farther off than half a parallax: under no eye's zone
    detail::readout_add(g, v, zones, {x + 2.0f * half * depth / (200.0f * v.p0), 0, -depth}, radius, false, 0);
    detail::readout_end(g, zones, r);
    CHECK(!r.under_zone);
}

// Review M4: "past the threshold" is strictly past it.
NNH_TEST(stereo_readout_threshold_is_strict) {
    detail::ReadoutZones zones;
    zones.count = 1;
    zones.threshold = 1.5f;
    detail::ReadoutFrame f;
    f.any = f.under_zone = true;
    f.zone_nearest = -1.5f;
    nnh::StereoReadout r;
    detail::readout_end(f, zones, r);
    CHECK(r.frames == 1 && r.frames_over == 0);
    f.zone_nearest = -1.51f;
    detail::readout_end(f, zones, r);
    CHECK(r.frames == 2 && r.frames_over == 1);
}

NNH_TEST(stereo_readout_zone_over_nearest_reports_its_pop_out) {
    const detail::ReadoutView v = view();
    detail::ReadoutZones zones;
    zones.rects[0] = {0, 0, 40, 20};    // top-left: nothing there
    zones.rects[1] = {190, 110, 20, 20}; // the centre
    zones.count = 2;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, zones, {0, 0, -2.5f}, 0.2f, false, 0);  // centre, in front
    detail::readout_add(f, v, zones, {2, 0, -1.5f}, 0.1f, false, 1);  // nearer, off to the right: not under a zone
    detail::readout_add(f, v, zones, {0, 0, -20}, 0.2f, false, 2);    // under the zone, behind the screen
    nnh::StereoReadout r;
    detail::readout_end(f, zones, r);
    CHECK(r.under_zone && r.zone_draw == 0 && near(r.zone_nearest, detail::frame_parallax(v.frame, 2.3f)));
    CHECK(r.nearest_draw == 1 && r.nearest < r.zone_nearest);
}

NNH_TEST(stereo_readout_no_overlap_reads_none) {
    const detail::ReadoutView v = view();
    detail::ReadoutZones zones;
    zones.rects[0] = {0, 0, 10, 10};
    zones.count = 1;
    detail::ReadoutFrame f;
    detail::readout_add(f, v, zones, {0, 0, -2.5f}, 0.2f, false, 0);
    nnh::StereoReadout r;
    detail::readout_end(f, zones, r);
    CHECK(!r.under_zone && r.zone_nearest == 0.0f && r.zone_draw == -1 && r.frames_over == 0);
}

NNH_TEST(stereo_readout_seven_of_100_frames_over) {
    const detail::ReadoutView v = view();
    detail::ReadoutZones zones;
    zones.rects[0] = {150, 80, 100, 80};
    zones.count = 1;
    zones.threshold = 1.5f;
    nnh::StereoReadout r;
    for (int frame = 0; frame < 100; ++frame) {
        detail::ReadoutFrame f;
        const bool over = frame % 14 == 3; // 7 frames: 3, 17, … 87
        detail::readout_add(f, v, zones, {0, 0, over ? -3.0f : -4.9f}, 0.05f, false, 0); // −6.6 px or −0.4 px
        detail::readout_end(f, zones, r);
    }
    CHECK(r.frames == 100 && r.frames_over == 7);
}

NNH_TEST(stereo_readout_overlay_line_format) {
    nnh::StereoReadout r;
    char line[96] = {};
    CHECK(!detail::readout_line(r, true, line, sizeof line)); // one picture: no line
    r.stereo = true;
    r.nearest = -9.81f, r.nearest_draw = 3, r.farthest = 10.4f, r.farthest_draw = 0;
    r.under_zone = true, r.zone_nearest = -1.5f, r.frames_over = 7, r.frames = 100;
    CHECK(detail::readout_line(r, true, line, sizeof line) &&
          std::strcmp(line, "stereo -9.8#3 +10.4#0 hud -1.5 7/100") == 0);
    CHECK(detail::readout_line(r, false, line, sizeof line) && std::strcmp(line, "stereo -9.8#3 +10.4#0") == 0);
}

namespace {
void stereo_frame(float slider) {
    nnh::shutdown();
    fake::reset();
    fake::set_capabilities({nnh::Capability::SecondScreen, nnh::Capability::Stereo3D});
    fake::set_stereo_slider(slider);
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 16;
    CHECK(nnh::init(config));
    g_cube = cube(0.2f);
    next_frame();
}
} // namespace

NNH_TEST(stereo_readout_after_frame) {
    stereo_frame(1.0f);
    const nnh::Rect zone{180, 100, 40, 40};
    nnh::gfx3d::set_hud_zones(Screen::Top, &zone, 1, 2.0f);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({3, 0, -10}));   // call 0: off-centre, behind
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 2.5f}));  // call 1: 2.5 ahead, under the zone
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -40}));   // call 2: farthest
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 30, 0}));    // call 3: culled
    next_frame();
    const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
    if constexpr (nnh::build::kDevToolsEnabled) {
        CHECK(r.stereo && r.nearest_draw == 1 && r.farthest_draw == 2 && r.under_zone && r.zone_draw == 1);
        CHECK(r.nearest < -9.0f && r.zone_nearest == r.nearest && r.frames == 1 && r.frames_over == 1);
        next_frame(); // a frame without 3D: one picture, the counts kept
        const nnh::StereoReadout mono = nnh::gfx3d::stereo_readout();
        CHECK(!mono.stereo && mono.nearest == 0.0f && mono.nearest_draw == -1 && mono.frames == 1);
        nnh::gfx3d::set_hud_zones(Screen::Top, nullptr, 0);
        CHECK(nnh::gfx3d::stereo_readout().frames == 0);
    } else {
        CHECK(!r.stereo && r.frames == 0 && r.nearest_draw == -1); // Release: zeros
    }
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(stereo_readout_mono_frame_reads_not_stereo) {
    stereo_frame(0.0f);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 2.5f}));
    next_frame();
    const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
    CHECK(!r.stereo && r.nearest == 0.0f && r.farthest == 0.0f && r.nearest_draw == -1 && r.frames == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(stereo_readout_too_many_zones_asserts) {
    stereo_frame(1.0f);
    CHECK(asserts_or_is_ignored([] {
        const nnh::Rect zones[5] = {};
        nnh::gfx3d::set_hud_zones(Screen::Top, zones, 5);
    }));
    CHECK(asserts_or_is_ignored([] {
        const nnh::Rect zone{};
        nnh::gfx3d::set_hud_zones(Screen::Bottom, &zone, 1);
    }));
    g_cube.reset();
    nnh::shutdown();
}
