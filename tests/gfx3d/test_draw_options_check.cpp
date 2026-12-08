// Spec 040 FR-15 (T1.1, AC-12): invalid presentation options assert in Debug/Development and record nothing in
// Release; valid ones are recorded with their group and fades.

#include <cmath>

#include "gfx3d/draw_options_check.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::DrawGroup3D;
using nnh::DrawOptions3D;
using nnh::Screen;

namespace {
nnh::Mesh g_cube;

void draw_with(const DrawOptions3D& o) { nnh::gfx3d::draw(Screen::Top, g_cube, at({}), o); }
} // namespace

NNH_TEST(draw_options_check_accepts_the_defaults_and_valid_fades) {
    CHECK(nnh::detail::draw_options_problem({}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.near_fade = 2}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.fade_start = 0, .fade_end = 5}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.group = DrawGroup3D::Overlay, .near_fade = 1}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.group = DrawGroup3D::Background}) == nullptr);
}

NNH_TEST(draw_options_check_refuses_bad_values) {
    CHECK(nnh::detail::draw_options_problem({.near_fade = -1}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.fade_start = 5, .fade_end = 5}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.fade_start = 6, .fade_end = 5}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.near_fade = NAN}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.fade_start = INFINITY, .fade_end = INFINITY}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.group = static_cast<DrawGroup3D>(3)}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.group = DrawGroup3D::Background, .near_fade = 1}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.group = DrawGroup3D::Background, .fade_end = 4}) != nullptr);
}

NNH_TEST(negative_near_fade_asserts) {
    restart();
    g_cube = cube();
    next_frame();
    CHECK(asserts_or_is_ignored([] { draw_with({.near_fade = -0.5f}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(fade_end_not_past_start_asserts) {
    restart();
    g_cube = cube();
    next_frame();
    CHECK(asserts_or_is_ignored([] { draw_with({.fade_start = 10, .fade_end = 10}); }));
    CHECK(asserts_or_is_ignored([] { draw_with({.fade_start = 10, .fade_end = 2}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(non_finite_fade_asserts) {
    restart();
    g_cube = cube();
    next_frame();
    CHECK(asserts_or_is_ignored([] { draw_with({.near_fade = NAN}); }));
    CHECK(asserts_or_is_ignored([] { draw_with({.fade_start = 1, .fade_end = INFINITY}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(background_with_fade_asserts) {
    restart();
    g_cube = cube();
    next_frame();
    CHECK(asserts_or_is_ignored([] { draw_with({.group = DrawGroup3D::Background, .near_fade = 1}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(draw_options_group_and_fades_are_recorded) {
    restart();
    g_cube = cube();
    next_frame();
    draw_with({.group = DrawGroup3D::Overlay, .near_fade = 2, .fade_start = 3, .fade_end = 9});
    const nnh::detail::DrawRecord& r = nnh::detail::state3d().records[0];
    CHECK(nnh::detail::record_group(r) == DrawGroup3D::Overlay);
    CHECK(r.near_fade == 2 && r.fade_start == 3 && r.fade_end == 9);
    CHECK((r.flags & nnh::detail::kRecordBillboard) == 0);
    next_frame();
    g_cube.reset();
    nnh::shutdown();
}
