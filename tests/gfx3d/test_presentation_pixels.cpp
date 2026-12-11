// Spec 040 pixels through core and the fake platform's rasteriser (T2.4, T4.4, T4.6; AC-3, AC-4, AC-5, AC-7): additive
// blending, overlays over everything (mono and stereo), distance and near fades, background draws, billboards, and no
// allocation over a frame using every option.

#include "alloc_counter.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d_fixture.hpp"
#include "nnh/memory.hpp"
#include "presentation_fixture.hpp"

using namespace gfx3d_test;
using namespace presentation_test;
using nnh::DrawGroup3D;
using nnh::Screen;

NNH_TEST(additive_red_over_blue_is_magenta_either_order) {
    for (int order = 0; order < 2; ++order) {
        restart_pixels();
        g_a = cube(1.5f), g_b = cube(1.5f);
        next_frame();
        const nnh::Material3D red = unlit({255, 0, 0, 255}, nnh::AlphaMode::Add);
        const nnh::Material3D blue = unlit({0, 0, 255, 255}, nnh::AlphaMode::Add);
        const nnh::Material3D* first = order == 0 ? &red : &blue;
        const nnh::Material3D* second = order == 0 ? &blue : &red;
        nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 0}), {.material = first});
        nnh::gfx3d::draw(Screen::Top, g_b, at({0.3f, 0, 0.5f}), {.material = second});
        next_frame();
        CHECK(same(fake::pixel_3d(200, 120), {255, 0, 255}));
        release();
    }
}

NNH_TEST(blended_red_over_blue_is_red) {
    restart_pixels();
    g_a = cube(2), g_b = cube(1);
    next_frame();
    const nnh::Material3D blue = unlit({0, 0, 255, 255});
    const nnh::Material3D red = unlit({255, 0, 0, 255}, nnh::AlphaMode::Blend);
    const nnh::Material3D add = unlit({255, 0, 0, 255}, nnh::AlphaMode::Add);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 0}), {.material = &blue});
    nnh::gfx3d::draw(Screen::Top, g_b, at({0, 0, 1.5f}), {.material = &red});
    nnh::gfx3d::draw(Screen::Top, g_b, at({-2.2f, 0, 1.5f}), {.material = &add}); // over the clear colour
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 0, 0}));
    const nnh::ScreenPoint p = nnh::gfx3d::to_screen(Screen::Top, {-2.2f, 0, 1.5f});
    CHECK(same(fake::pixel_3d(int(p.pixel.x), int(p.pixel.y)), {255, 0, 0})); // black + red
    release();
}

NNH_TEST(overlay_marker_inside_sphere_visible) {
    restart_pixels();
    g_a = sphere(2), g_b = cube(0.4f);
    next_frame();
    const nnh::Material3D white = unlit({255, 255, 255, 255}), red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &white});
    nnh::gfx3d::draw(Screen::Top, g_b, at({}), {.material = &red, .group = DrawGroup3D::Overlay});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 0, 0}));
    CHECK(same(fake::pixel_3d(200, 60), {255, 255, 255})); // the sphere around it
    release();
}

NNH_TEST(marker_without_overlay_hidden) {
    restart_pixels();
    g_a = sphere(2), g_b = cube(0.4f);
    next_frame();
    const nnh::Material3D white = unlit({255, 255, 255, 255}), red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &white});
    nnh::gfx3d::draw(Screen::Top, g_b, at({}), {.material = &red});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 255, 255}));
    release();
}

NNH_TEST(later_overlay_on_top_whichever_nearer) {
    restart_pixels();
    g_a = cube(1), g_b = cube(1);
    next_frame();
    const nnh::Material3D green = unlit({0, 255, 0, 255}), red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 2}), {.material = &green, .group = DrawGroup3D::Overlay});
    nnh::gfx3d::draw(Screen::Top, g_b, at({0, 0, -2}), {.material = &red, .group = DrawGroup3D::Overlay});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 0, 0})); // the farther one, drawn later
    release();
}

NNH_TEST(overlay_stereo_eyes_differ_by_depth_parallax) {
    restart_pixels(1.0f);
    g_a = sphere(3), g_b = cube(0.3f);
    next_frame();
    const nnh::Material3D white = unlit({255, 255, 255, 255}), red = unlit({255, 0, 0, 255});
    const nnh::Vec3 marker{0, 0, -2}; // inside the sphere, 7 units ahead (the focal plane is at 5)
    nnh::Camera3D wide;
    wide.stereo.strength = 2; // a wide separation, so the parallax is several pixels
    nnh::gfx3d::set_camera(Screen::Top, wide);
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &white});
    nnh::gfx3d::draw(Screen::Top, g_b, at(marker), {.material = &red, .group = DrawGroup3D::Overlay});
    next_frame();
    const nnh::Camera3D cam = nnh::gfx3d::camera(Screen::Top);
    for (int eye = 0; eye < 2; ++eye) {
        const nnh::ScreenPoint want = nnh::gfx3d::to_screen(cam, marker, eye == 0 ? nnh::Eye::Left : nnh::Eye::Right, 1);
        const float got = red_centre_x(static_cast<std::uint8_t>(eye), 120);
        std::printf("    eye %d red centre %.2f, to_screen %.2f\n", eye, got, want.pixel.x);
        CHECK(got > 0 && std::fabs(got - want.pixel.x) < 1.0f);
    }
    CHECK(red_centre_x(0, 120) != red_centre_x(1, 120));
    release();
}

NNH_TEST(streak_invisible_past_fade_end) {
    restart_pixels();
    g_a = cube(1);
    next_frame();
    const nnh::Material3D glass = unlit({255, 255, 255, 255}, nnh::AlphaMode::Blend);
    const nnh::Vec3 at_depth[3] = {{-1.2f, 0, 2}, {0, 0, -5}, {6, 0, -25}}; // depths 3, 10, 30 (fade 5..15)
    for (const nnh::Vec3 p : at_depth)
        nnh::gfx3d::draw(Screen::Top, g_a, at(p), {.material = &glass, .fade_start = 5, .fade_end = 15});
    next_frame();
    int value[3];
    for (int i = 0; i < 3; ++i) {
        const nnh::ScreenPoint s = nnh::gfx3d::to_screen(Screen::Top, at_depth[i] + nnh::Vec3{0, 0, 0.5f});
        value[i] = fake::pixel_3d(int(s.pixel.x), int(s.pixel.y)).r;
    }
    std::printf("    depths 2.5, 9.5, 29.5: %d %d %d\n", value[0], value[1], value[2]);
    CHECK(value[0] == 255 && value[1] > 100 && value[1] < 160 && value[2] == 0);
    release();
}

NNH_TEST(plane_through_near_range_clear_near_solid_far) {
    restart_pixels();
    g_a = plane(20, 16);
    next_frame();
    nnh::Camera3D cam;
    cam.position = {0, 0.3f, 0};
    nnh::gfx3d::set_camera(Screen::Top, cam);
    const nnh::Material3D white = unlit({255, 255, 255, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -10}), {.material = &white, .near_fade = 3});
    next_frame();
    const int near_edge = fake::pixel_3d(200, 236).r, far_part = fake::pixel_3d(200, 128).r;
    std::printf("    near edge %d, far part %d\n", near_edge, far_part);
    CHECK(near_edge < 70 && far_part == 255);
    CHECK(fake::pixel_3d(200, 60).r == 0); // the sky above the horizon
    release();
}

NNH_TEST(object_beyond_small_background_drawn_over_it) {
    restart_pixels();
    g_a = sphere(1, false), g_b = cube(4);
    next_frame();
    nnh::Camera3D cam;
    cam.position = {7, 3, 60};
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::Material3D sky = unlit({0, 0, 255, 255});
    sky.cull_back = false; // seen from inside
    const nnh::Material3D red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw(Screen::Top, g_b, at({7, 3, 10}), {.material = &red}); // 50 units ahead
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &sky, .group = DrawGroup3D::Background});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 0, 0}));
    const nnh::Color corner = fake::pixel_3d(10, 10), top = fake::pixel_3d(200, 30);
    std::printf("    corner %d %d %d top %d %d %d\n", corner.r, corner.g, corner.b, top.r, top.g, top.b);
    CHECK(same(corner, {0, 0, 255})); // the sky, not cut by the far plane
    release();
}

// ---- Billboards (T4.4) -------------------------------------------------------------------------------------------

namespace {

/// The number of pure red pixels on row `y` of the last picture.
int red_run(int y) {
    int n = 0;
    for (int x = 0; x < 400; ++x) n += same(fake::pixel_3d(x, y), {255, 0, 0}) ? 1 : 0;
    return n;
}

} // namespace

NNH_TEST(billboard_faces_camera_pixels) {
    restart_pixels();
    CHECK(nnh::gfx3d::reserve_billboards(4).ok());
    next_frame();
    nnh::Camera3D cam;
    cam.position = {4, 3, 6};
    nnh::gfx3d::point_at(cam, {});
    nnh::gfx3d::set_camera(Screen::Top, cam);
    const nnh::Material3D red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .size = {2, 2}, .material = &red});
    next_frame();
    const nnh::ScreenPoint c = nnh::gfx3d::to_screen(cam, {});
    CHECK(same(fake::pixel_3d(int(c.pixel.x), int(c.pixel.y)), {255, 0, 0}));
    // Facing the camera: a square on the screen (equal width and height through the centre).
    int w = 0, h = 0;
    for (int x = 0; x < 400; ++x) w += same(fake::pixel_3d(x, int(c.pixel.y)), {255, 0, 0}) ? 1 : 0;
    for (int y = 0; y < 240; ++y) h += same(fake::pixel_3d(int(c.pixel.x), y), {255, 0, 0}) ? 1 : 0;
    std::printf("    billboard %d x %d pixels\n", w, h);
    CHECK(w > 20 && std::abs(w - h) <= 1);
    release();
}

NNH_TEST(pixel_sized_billboard_16px_wide) {
    restart_pixels();
    CHECK(nnh::gfx3d::reserve_billboards(4).ok());
    next_frame();
    const nnh::Material3D red = unlit({255, 0, 0, 255});
    for (const float z : {3.0f, -25.0f, -80.0f}) {
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, z}, .size = {16, 16}, .size_in_pixels = true,
                                                 .material = &red});
        next_frame();
        std::printf("    at view depth %g: %d pixels\n", 5 - z, red_run(120));
        CHECK(red_run(120) == 16);
    }
    release();
}

NNH_TEST(overlay_billboard_reticle_over_sphere) {
    restart_pixels();
    CHECK(nnh::gfx3d::reserve_billboards(4).ok());
    g_a = sphere(2);
    next_frame();
    const nnh::Material3D white = unlit({255, 255, 255, 255}), red = unlit({255, 0, 0, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &white});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, -1}, .size = {12, 12}, .size_in_pixels = true,
                                             .material = &red},
                               {.group = DrawGroup3D::Overlay});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {255, 0, 0}) && red_run(120) == 12);
    release();
}

NNH_TEST(additive_billboards_add) {
    restart_pixels();
    CHECK(nnh::gfx3d::reserve_billboards(4).ok());
    next_frame();
    const nnh::Material3D red = unlit({255, 0, 0, 255}, nnh::AlphaMode::Add);
    const nnh::Material3D blue = unlit({0, 0, 255, 255}, nnh::AlphaMode::Add);
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, 0, 0}, .material = &red});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0.3f, 0, 1}, .material = &blue});
    next_frame();
    CHECK(same(fake::pixel_3d(205, 120), {255, 0, 255}));
    CHECK(nnh::gfx3d::stats().submissions == 2);
    release();
}

// ---- No allocation (T4.6, AC-12) ---------------------------------------------------------------------------------

namespace {

void every_option() {
    static const nnh::Material3D glow = unlit({255, 160, 40, 200}, nnh::AlphaMode::Add);
    static const nnh::Material3D white = unlit({255, 255, 255, 255});
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &white, .group = DrawGroup3D::Background});
    nnh::gfx3d::draw(Screen::Top, g_b, at({0, 0, 2}), {.near_fade = 4});
    nnh::gfx3d::draw(Screen::Top, g_b, at({1, 0, -10}), {.material = &glow, .fade_start = 5, .fade_end = 30});
    nnh::gfx3d::draw(Screen::Top, g_b, at({0, 0, 0}), {.group = DrawGroup3D::Overlay});
    for (int i = 0; i < 8; ++i)
        nnh::gfx3d::draw_billboard(Screen::Top, {.position = {static_cast<float>(i) - 4, 1, 0}, .size = {10, 10},
                                                 .size_in_pixels = i % 2 == 0, .material = &glow, .rotation = 0.2f},
                                   {.fade_start = 4, .fade_end = 9});
    nnh::gfx3d::draw_billboard(Screen::Top, {.position = {0, -1, 0}, .facing = nnh::Facing3D::Axis},
                               {.group = DrawGroup3D::Overlay});
    // Part B (AC-12): the fog, a screen saturation, a draw overriding it, a material out of the fog.
    static nnh::Material3D marker = [] {
        nnh::Material3D m = unlit({255, 255, 0, 255});
        m.fog = false;
        return m;
    }();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = {90, 100, 120, 255}, .start = 2, .end = 20});
    nnh::gfx3d::set_saturation(Screen::Top, 0.5f);
    nnh::gfx3d::draw(Screen::Top, g_b, at({-1, 0, -6}), {.saturation = 1});
    nnh::gfx3d::draw(Screen::Top, g_b, at({1, 0, -6}), {.material = &marker});
}

} // namespace

NNH_TEST(frame_with_every_option_allocates_nothing) {
    restart_pixels(1.0f); // stereo too
    CHECK(nnh::gfx3d::reserve_billboards(16).ok());
    g_a = sphere(1, false), g_b = cube(1);
    next_frame();
    every_option(); // warm-up frame
    next_frame();
    const int live = nnh::mem::live_allocations();
    nnh::test::alloc_counter::reset();
    nnh::test::alloc_counter::enable(true);
    every_option();
    next_frame();
    nnh::test::alloc_counter::enable(false);
    CHECK(nnh::test::alloc_counter::count() == 0 && nnh::mem::live_allocations() == live);
    CHECK(nnh::gfx3d::stats().draws == 15 && nnh::gfx3d::stats().eyes == 2);
    nnh::gfx3d::set_fog(Screen::Top, {});
    nnh::gfx3d::set_saturation(Screen::Top, 1);
    release();
}