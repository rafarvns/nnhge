// Spec 040 through the pass (T2.1, T2.3): additive is valid and drawn with the blended draws; make_draw fills the depth
// state and the fade; a draw that can fade is drawn blended; background draws first with the rotation-only view;
// overlays last without the depth test; submissions counted per drawn submesh in the first picture.

#include <cmath>

#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d_fixture.hpp"
#include "nnh/system.hpp"

using namespace gfx3d_test;
using nnh::DrawGroup3D;
using nnh::Screen;

namespace {

nnh::Mesh g_cube;

bool close(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

/// The view-space centre of a draw's raw cube (decode folded in: q = 0 is the centre).
nnh::Vec3 centre(const nnh::platform::Draw3D& d) { return {d.model_view[3], d.model_view[7], d.model_view[11]}; }

} // namespace

NNH_TEST(add_is_a_valid_alpha_mode) {
    restart();
    g_cube = cube();
    next_frame();
    const nnh::Material3D glow{.base_color = {255, 128, 0, 255}, .alpha = nnh::AlphaMode::Add, .lit = false};
    nnh::Material3D copy = glow;
    CHECK(nnh::detail::check_material(copy) && copy.alpha == nnh::AlphaMode::Add);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -1}), {.material = &glow}); // first call, additive
    nnh::gfx3d::draw(Screen::Top, g_cube, at({1, 0, 0}));                     // opaque
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 2);
    CHECK(d[0]->material.alpha == 0 && d[1]->material.alpha == 3); // with the blended draws, after the opaque one
    CHECK(d[1]->depth == 0);
    auto made = nnh::make_cube(1, glow); // a mesh may carry it too
    CHECK(made.ok());
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(make_draw_fills_depth_and_fade) {
    restart();
    g_cube = cube();
    next_frame();
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.near_fade = 10});                       // reaches the range
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.fade_start = 3, .fade_end = 7});        // the far side passes 3
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.group = DrawGroup3D::Overlay});
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 3);
    // Both faders are blended now: back to front, the tie in call order.
    CHECK(close(d[0]->fade[0], -0.1f) && close(d[0]->fade[1], -0.01f) && d[0]->fade[2] == 0 && d[0]->fade[3] == 1);
    CHECK(d[1]->fade[0] == 0 && d[1]->fade[1] == 1 && close(d[1]->fade[2], 0.25f) && close(d[1]->fade[3], 1.75f));
    CHECK(d[0]->depth == 0 && d[1]->depth == 0 && d[2]->depth == 1);
    CHECK(d[2]->fade[0] == 0 && d[2]->fade[1] == 1 && d[2]->fade[2] == 0 && d[2]->fade[3] == 1);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(fade_on_opaque_forces_blend_state) {
    restart();
    g_cube = cube();
    next_frame();
    const nnh::Material3D cut{.alpha = nnh::AlphaMode::Cutout};
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.near_fade = 10});                  // opaque, biting: blended
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.material = &cut, .near_fade = 10}); // cut-out, biting: blended
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.near_fade = 1});                   // can't bite: as before
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 3);
    CHECK(d[0]->material.alpha == 0 && d[0]->fade[0] == 0 && d[0]->fade[1] == 1); // the non-biting one, opaque
    CHECK(d[1]->material.alpha == 2 && d[2]->material.alpha == 2);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(opaque_with_biting_fade_in_blended_group) {
    restart();
    g_cube = cube();
    next_frame();
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 0}), {.fade_start = 1, .fade_end = 4}); // first call, fades
    nnh::gfx3d::draw(Screen::Top, g_cube, at({2, 0, 0}));                                  // opaque, later call
    nnh::gfx3d::draw(Screen::Top, g_cube, at({-2, 0, 0}), {.fade_start = 50, .fade_end = 60}); // too near to fade
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 3);
    CHECK(close(centre(*d[0]).x, 2) && close(centre(*d[1]).x, -2) && close(centre(*d[2]).x, 0));
    CHECK(d[0]->material.alpha == 0 && d[1]->material.alpha == 0 && d[2]->material.alpha == 2);
    CHECK(nnh::gfx3d::stats().draws == 3);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(background_draw_depth_1_rotation_view) {
    restart();
    g_cube = cube();
    next_frame();
    nnh::Camera3D cam;
    cam.position = {100, 0, 5}; // far from the origin: a world draw there would be culled
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 0}));                                     // culled
    nnh::gfx3d::draw(Screen::Top, g_cube, at({100, 0, 0}));                                   // in view
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -3}), {.group = DrawGroup3D::Background}); // last call
    next_frame();
    const nnh::platform::Draw3D* d[4];
    CHECK(last_draws(d, 4) == 2 && nnh::gfx3d::stats().culled == 1);
    CHECK(d[0]->depth == 1 && d[1]->depth == 0); // drawn first
    const float k = 0.9f * 100.0f / (3.0f + 0.8660254f);
    const nnh::Vec3 c = centre(*d[0]);
    CHECK(close(c.x, 0, 1e-3f) && close(c.y, 0, 1e-3f) && close(c.z, -3 * k, 1e-2f)); // relative to the camera
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(overlay_depth_1_last) {
    restart();
    g_cube = cube();
    next_frame();
    const nnh::Material3D glass{.base_color = {255, 255, 255, 100}, .alpha = nnh::AlphaMode::Blend};
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 2}), {.group = DrawGroup3D::Overlay});  // nearest, first call
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -9}), {.group = DrawGroup3D::Overlay}); // farthest
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -1}), {.material = &glass});
    nnh::gfx3d::draw(Screen::Top, g_cube, at({1, 0, 0}));
    next_frame();
    const nnh::platform::Draw3D* d[6];
    CHECK(last_draws(d, 6) == 4);
    CHECK(d[0]->material.alpha == 0 && d[1]->material.alpha == 2 && d[0]->depth == 0 && d[1]->depth == 0);
    CHECK(d[2]->depth == 1 && d[3]->depth == 1);
    CHECK(close(centre(*d[2]).z, -3) && close(centre(*d[3]).z, -14)); // call order, whichever is nearer
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(submissions_one_per_submesh) {
    restart();
    g_cube = cube();
    next_frame();
    for (int i = 0; i < 3; ++i) nnh::gfx3d::draw(Screen::Top, g_cube, at({static_cast<float>(i) - 1, 0, 0}));
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, 50})); // behind the camera: culled, not submitted
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 3);
    next_frame();
    CHECK(nnh::gfx3d::stats().submissions == 0);
    g_cube.reset();
    // Stereo: the first picture's count, not both eyes'.
    nnh::shutdown();
    fake::reset();
    fake::set_capabilities({nnh::Capability::SecondScreen, nnh::Capability::Stereo3D});
    fake::set_stereo_slider(1.0f);
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 16;
    CHECK(nnh::init(config));
    g_cube = cube();
    next_frame();
    nnh::gfx3d::draw(Screen::Top, g_cube, at({}));
    nnh::gfx3d::draw(Screen::Top, g_cube, at({1, 0, 0}));
    next_frame();
    CHECK(nnh::gfx3d::stats().eyes == 2 && nnh::gfx3d::stats().submissions == 2);
    g_cube.reset();
    nnh::shutdown();
}
