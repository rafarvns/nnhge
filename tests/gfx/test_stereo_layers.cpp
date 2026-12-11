// 2D at a stereo depth on the fake platform (spec 041 FR-5 – FR-9, T2.2 – T2.6): a layer's parallax moves its sprites,
// text, shapes and tile quads by whole pixels per eye, other layers and the debug pass stay; the slider scales it, one
// picture leaves the frame as before; scopes override layers and nest; the depth form follows the camera; the front
// limit clamps; a sprite in a scope at a world point's depth lands on each eye's to_screen.

#include <cmath>
#include <cstring>
#include <utility>

#include "../gfx3d/gfx3d_fixture.hpp"
#include "draw_items.hpp"
#include "gfx/gfx_state.hpp"
#include "nnh/debug.hpp"
#include "nnh/stereo.hpp"

using namespace gfx3d_test;
using nnh::Screen;
using nnh::platform::DrawItem2D;
namespace stereo = nnh::stereo;

namespace {

nnh::Mesh g_cube;
nnh::Texture g_tile;

void restart_stereo(float slider, int max_tiles = 64) {
    g_cube.reset();
    g_tile.reset();
    nnh::shutdown();
    fake::reset();
    fake::set_capabilities({nnh::Capability::SecondScreen, nnh::Capability::Stereo3D});
    fake::set_stereo_slider(slider);
    nnh::AppConfig config;
    config.gfx.max_draws_3d = 16;
    config.gfx.max_tiles = max_tiles;
    CHECK(nnh::init(config));
    g_cube = cube();
    auto loaded = nnh::load_texture("tile");
    CHECK(loaded.ok());
    g_tile = loaded ? std::move(loaded.value()) : nnh::Texture{};
    next_frame();
}

void finish() {
    g_cube.reset();
    g_tile.reset();
    nnh::shutdown();
}

int g_tile_source = 0;

/// Three 16-px tiles at x = 0, 16, 32 on `layer`.
void draw_tiles(int layer) {
    nnh::detail::TileBatchRecord t;
    t.expand = [](const nnh::detail::TileExpandRequest& r) {
        nnh::detail::TileExpandResult out;
        for (int i = 0; i < 3 && out.written < r.capacity; ++i)
            r.out[out.written++] = {static_cast<std::int16_t>(i * 16), 0, 16, 0, 0};
        return out;
    };
    t.source = &g_tile_source;
    t.texture_slot = nnh::TextureAccess::slot(g_tile);
    t.texture_generation = nnh::TextureAccess::generation(g_tile);
    t.tile_w = t.tile_h = 16;
    nnh::detail::gfx_record_tiles(Screen::Top, layer, t);
}

/// The scene: a sprite, a text glyph and a rectangle on layer 9, a rectangle on layer 10, tiles on layer 9, a cube.
/// 2D items per eye: sprite, glyph, rect 9, rect 10 (the tiles are a batch).
constexpr int kPerEye = 4;
void scene() {
    nnh::gfx::draw(Screen::Top, g_tile, {100, 50}, {.layer = 9});
    nnh::gfx::draw_text(Screen::Top, {120, 50}, "A", {.layer = 9});
    nnh::gfx::fill_rect(Screen::Top, {140, 50, 10, 10}, nnh::colors::red, {.layer = 9});
    nnh::gfx::fill_rect(Screen::Top, {200, 50, 10, 10}, nnh::colors::green, {.layer = 10});
    draw_tiles(9);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -2}));
}

const DrawItem2D& item(int eye, int i) { return fake::state().last_frame_items[eye * kPerEye + i]; }

/// The x of every 2D item and of the first tile quad of each eye, after a frame of scene().
struct Xs {
    float items[2][kPerEye] = {};
    int tile[2] = {};
    int item_count = 0;
    int tile_batches = 0;
};
Xs frame_xs() {
    scene();
    next_frame();
    Xs x;
    x.item_count = fake::state().last_frame_item_count;
    const nnh::platform_fake::FakeTiles& t = fake::state().last_frame_tiles;
    x.tile_batches = t.batch_count;
    for (int eye = 0; eye < 2; ++eye) {
        for (int i = 0; i < kPerEye; ++i) x.items[eye][i] = item(eye, i).x;
        if (eye < t.batch_count) x.tile[eye] = t.quads[t.batches[eye].first_quad].x;
    }
    return x;
}

} // namespace

NNH_TEST(stereo_layers_layer_6px_eyes_6_apart) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    CHECK(plain.item_count == 2 * kPerEye && plain.tile_batches == 2);
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f); // behind the screen: left −3, right +3
    const Xs deep = frame_xs();
    for (int i = 0; i < 3; ++i) {
        CHECK(deep.items[0][i] == plain.items[0][i] - 3.0f && deep.items[1][i] == plain.items[1][i] + 3.0f);
        CHECK(deep.items[1][i] - deep.items[0][i] == 6.0f);
    }
    CHECK(deep.tile[0] == plain.tile[0] - 3 && deep.tile[1] == plain.tile[1] + 3);
    finish();
}

NNH_TEST(stereo_layers_other_layers_identical) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    stereo::set_layer_parallax(Screen::Top, 9, -6.0f);
    const Xs deep = frame_xs();
    CHECK(deep.items[0][3] == plain.items[0][3] && deep.items[1][3] == plain.items[1][3]);
    CHECK(deep.items[0][0] == plain.items[0][0] + 3.0f && deep.items[1][0] == plain.items[1][0] - 3.0f);
    finish();
}

NNH_TEST(stereo_layers_slider_half_3px) {
    restart_stereo(0.5f);
    const Xs plain = frame_xs();
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f); // 3 px at slider 0.5: left −1, right +2
    const Xs deep = frame_xs();
    CHECK(deep.items[0][2] == plain.items[0][2] - 1.0f && deep.items[1][2] == plain.items[1][2] + 2.0f);
    CHECK(deep.tile[0] == plain.tile[0] - 1 && deep.tile[1] == plain.tile[1] + 2);
    finish();
}

NNH_TEST(stereo_layers_odd_5px_right_eye_takes_pixel) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    stereo::set_layer_parallax(Screen::Top, 9, 5.0f);
    const Xs deep = frame_xs();
    CHECK(deep.items[0][0] == plain.items[0][0] - 2.0f && deep.items[1][0] == plain.items[1][0] + 3.0f);
    finish();
}

NNH_TEST(stereo_layers_slider_0_one_list_equal_to_today) {
    restart_stereo(0.0f);
    scene();
    next_frame();
    const int n = fake::state().last_frame_item_count;
    DrawItem2D before[kPerEye];
    std::memcpy(before, fake::state().last_frame_items, sizeof before);
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f);
    scene();
    next_frame();
    CHECK(n == kPerEye && fake::state().last_frame_item_count == kPerEye);
    CHECK(nnh_test::same_items(before, fake::state().last_frame_items, kPerEye)); // by field: items have padding
    finish();
}

NNH_TEST(stereo_layers_no_3d_frame_unmoved) {
    restart_stereo(1.0f);
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f);
    nnh::gfx::fill_rect(Screen::Top, {140, 50, 10, 10}, nnh::colors::red, {.layer = 9});
    next_frame(); // part A: a frame without 3D draws is one picture, its 2D at screen depth
    CHECK(fake::state().last_frame_item_count == 1 && fake::state().last_frame_items[0].x == 140.0f);
    finish();
}

NNH_TEST(stereo_layers_budgets_spent_once) {
    restart_stereo(1.0f, 3);
    stereo::set_layer_parallax(Screen::Top, 9, -4.0f);
    frame_xs();
    const nnh::gfx::Stats s = nnh::gfx::stats();
    CHECK(s.tiles_last_frame == 3 && s.dropped_tiles == 0);
    CHECK(s.draws_last_frame == 5); // sprite, glyph, 2 rectangles, tiles
    CHECK(fake::state().last_frame_tiles.quad_count == 6);
    finish();
}

NNH_TEST(stereo_layers_debug_pass_unmoved) {
    restart_stereo(1.0f);
    stereo::set_layer_parallax(Screen::Top, 15, -10.0f);
    stereo::set_layer_parallax(Screen::Top, 0, -10.0f);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -2}));
    nnh::debug::print(Screen::Top, 2, 2, "hi");
    next_frame();
    const int n = fake::state().last_frame_item_count;
    CHECK(n == 4);
    const DrawItem2D* items = fake::state().last_frame_items;
    CHECK(n == 4 && items[0].x == items[2].x && items[1].x == items[3].x);
    finish();
}

NNH_TEST(stereo_layers_front_limit_clamps_layer) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    nnh::Camera3D cam;
    cam.stereo.max_pop_out = 8;
    cam.stereo.max_behind = 6;
    nnh::gfx3d::set_camera(Screen::Top, cam);
    stereo::set_layer_parallax(Screen::Top, 9, -20.0f); // stands 8 px in front: left +4, right −4
    stereo::set_layer_parallax(Screen::Top, 10, 30.0f); // 6 px behind: left −3, right +3
    const Xs clamped = frame_xs();
    CHECK(clamped.items[0][0] == plain.items[0][0] + 4.0f && clamped.items[1][0] == plain.items[1][0] - 4.0f);
    CHECK(clamped.items[0][3] == plain.items[0][3] - 3.0f && clamped.items[1][3] == plain.items[1][3] + 3.0f);
    finish();
}

NNH_TEST(stereo_layers_layer_parallax_persists_until_reset) {
    restart_stereo(1.0f);
    stereo::set_layer_parallax(Screen::Top, 9, -2.5f);
    next_frame();
    next_frame();
    CHECK(stereo::layer_parallax(Screen::Top, 9) == -2.5f && stereo::layer_parallax(Screen::Top, 8) == 0.0f);
    stereo::reset_layers(Screen::Top);
    CHECK(stereo::layer_parallax(Screen::Top, 9) == 0.0f);
    stereo::set_layer_parallax(Screen::Top, 9, 4.0f);
    restart_stereo(1.0f); // init() resets the layers
    CHECK(stereo::layer_parallax(Screen::Top, 9) == 0.0f);
    finish();
}

NNH_TEST(stereo_layers_scope_overrides_layer_and_nests) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f);
    {
        stereo::ParallaxScope outer(Screen::Top, -4.0f);
        nnh::gfx::draw(Screen::Top, g_tile, {100, 50}, {.layer = 9}); // −4: left +2, right −2
        {
            stereo::ParallaxScope inner(Screen::Top, 0.0f);
            nnh::gfx::draw_text(Screen::Top, {120, 50}, "A", {.layer = 9}); // 0: unmoved
        }
        nnh::gfx::fill_rect(Screen::Top, {140, 50, 10, 10}, nnh::colors::red, {.layer = 9}); // −4 again
    }
    nnh::gfx::fill_rect(Screen::Top, {200, 50, 10, 10}, nnh::colors::green, {.layer = 10}); // layer 10: 0
    draw_tiles(9); // after the scope: the layer's 6
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -2}));
    next_frame();
    CHECK(item(0, 0).x == plain.items[0][0] + 2.0f && item(1, 0).x == plain.items[1][0] - 2.0f);
    CHECK(item(0, 1).x == plain.items[0][1] && item(1, 1).x == plain.items[1][1]);
    CHECK(item(0, 2).x == plain.items[0][2] + 2.0f && item(1, 2).x == plain.items[1][2] - 2.0f);
    CHECK(item(0, 3).x == plain.items[0][3]);
    const nnh::platform_fake::FakeTiles& t = fake::state().last_frame_tiles;
    CHECK(t.quads[t.batches[0].first_quad].x == plain.tile[0] - 3);
    CHECK(t.quads[t.batches[1].first_quad].x == plain.tile[1] + 3);
    CHECK(nnh::detail::gfx_state().draws.scope_parallax() == nnh::detail::kNoOwnParallax);
    finish();
}

NNH_TEST(stereo_layers_scoped_tiles_carry_the_scope) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    {
        stereo::ParallaxScope s(Screen::Top, 8.0f);
        draw_tiles(9);
    }
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -2}));
    next_frame();
    const nnh::platform_fake::FakeTiles& t = fake::state().last_frame_tiles;
    CHECK(t.batch_count == 2 && t.quads[t.batches[0].first_quad].x == plain.tile[0] - 4 &&
          t.quads[t.batches[1].first_quad].x == plain.tile[1] + 4);
    finish();
}

NNH_TEST(stereo_layers_bottom_screen_asserts) {
    restart_stereo(1.0f);
    CHECK(asserts_or_is_ignored([] { stereo::set_layer_parallax(Screen::Bottom, 3, 2.0f); }));
    CHECK(asserts_or_is_ignored([] { stereo::ParallaxScope s(Screen::Bottom, 2.0f); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_layer_depth(Screen::Bottom, 3, 2.0f); }));
    CHECK(stereo::layer_parallax(Screen::Bottom, 3) == 0.0f && stereo::layer_parallax(Screen::Top, 3) == 0.0f);
    finish();
}

NNH_TEST(stereo_layers_out_of_range_asserts_and_clamps) {
    restart_stereo(1.0f);
    CHECK(asserts_or_is_ignored([] { stereo::set_layer_parallax(Screen::Top, 16, 2.0f); }));
    CHECK(asserts_or_is_ignored([] { stereo::set_layer_parallax(Screen::Top, -1, 2.0f); }));
    CHECK(asserts_or_is_ignored([] { stereo::set_layer_parallax(Screen::Top, 2, NAN); }));
    CHECK(stereo::layer_parallax(Screen::Top, 2) == 0.0f);
    CHECK(asserts_or_is_ignored([] { stereo::set_layer_parallax(Screen::Top, 2, 300.0f); }));
    if constexpr (!nnh::build::kAssertsEnabled) CHECK(stereo::layer_parallax(Screen::Top, 2) == stereo::kMaxParallax);
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_layer_depth(Screen::Top, 2, -1.0f); }));
    finish();
}

NNH_TEST(stereo_layers_layer_depth_is_parallax_of_depth) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    const nnh::Camera3D cam = nnh::gfx3d::camera(Screen::Top);
    nnh::gfx3d::set_layer_depth(Screen::Top, 9, 2.0f); // about −15.6 px: rounded −16 → left +8, right −8
    const nnh::stereo::EyeShift s = stereo::eye_shift(nnh::gfx3d::parallax(cam, 2.0f, 1.0f));
    const Xs deep = frame_xs();
    CHECK(s.left == 8 && s.right == -8);
    CHECK(deep.items[0][0] == plain.items[0][0] + 8.0f && deep.items[1][0] == plain.items[1][0] - 8.0f);
    finish();
}

NNH_TEST(stereo_layers_layer_depth_follows_camera) {
    restart_stereo(1.0f);
    const Xs plain = frame_xs();
    nnh::gfx3d::set_layer_depth(Screen::Top, 9, 2.0f);
    nnh::Camera3D cam;
    cam.stereo.focal_distance = 2; // the layer's depth is now the screen's
    nnh::gfx3d::set_camera(Screen::Top, cam);
    const Xs at_screen = frame_xs();
    CHECK(at_screen.items[0][0] == plain.items[0][0] && at_screen.items[1][0] == plain.items[1][0]);
    finish();
}

NNH_TEST(stereo_layers_layer_depth_replaces_pixel_form) {
    restart_stereo(1.0f);
    stereo::set_layer_parallax(Screen::Top, 9, 6.0f);
    nnh::gfx3d::set_layer_depth(Screen::Top, 9, 5.0f); // the focal plane: screen depth
    CHECK(stereo::layer_parallax(Screen::Top, 9) == 0.0f);
    const Xs a = frame_xs();
    nnh::gfx3d::set_layer_depth(Screen::Top, 9, 0.0f);
    const Xs b = frame_xs();
    CHECK(a.items[0][0] == b.items[0][0] && a.items[1][0] == b.items[1][0]);
    stereo::set_layer_parallax(Screen::Top, 9, 2.0f);
    CHECK(nnh::detail::gfx_state().layer_depth[9] == 0.0f);
    finish();
}

// Review (2026-12-08): with max_behind capping the separation at slider 1 but not at 0.5, the 3D picture at 0.5 keeps
// 0.65 of slider 1's depth, not half: pixel parallaxes follow it (FR-7: "scales with the slider like the 3D picture").
NNH_TEST(stereo_layers_pixel_parallax_scales_like_the_capped_picture) {
    restart_stereo(0.5f);
    const Xs plain = frame_xs();
    nnh::Camera3D cam;
    cam.stereo.max_behind = 8; // infinity 10.39 px at slider 1 → capped to 8; at 0.5 it is 5.2: not capped
    nnh::gfx3d::set_camera(Screen::Top, cam);
    stereo::set_layer_parallax(Screen::Top, 9, -6.0f); // × 0.125 / 0.1925 = −3.9 → −4: left +2, right −2
    const Xs deep = frame_xs();
    CHECK(deep.items[0][0] == plain.items[0][0] + 2.0f && deep.items[1][0] == plain.items[1][0] - 2.0f);
    finish();
}

NNH_TEST(stereo_layers_scoped_sprite_within_a_pixel_of_eye_to_screen) {
    const nnh::Vec3 points[] = {{0, 0, 2}, {1.2f, -0.4f, 0}, {-2, 1, -6}, {0.3f, 0.2f, 3.6f}};
    for (int run = 0; run < 4; ++run) {
        const float slider = run % 2 == 0 ? 1.0f : 0.5f;
        const float max_behind = run < 2 ? 0.0f : 8.0f;
        restart_stereo(slider);
        nnh::Camera3D set;
        set.stereo.max_behind = max_behind; // 8: caps the separation at slider 1 only (review, 2026-12-08)
        nnh::gfx3d::set_camera(Screen::Top, set);
        const nnh::Camera3D cam = nnh::gfx3d::camera(Screen::Top);
        for (const nnh::Vec3 p : points) {
            const nnh::ScreenPoint sp = nnh::gfx3d::to_screen(cam, p);
            {
                stereo::ParallaxScope at(Screen::Top, nnh::gfx3d::parallax(cam, sp.depth, 1.0f));
                nnh::gfx::draw(Screen::Top, g_tile, sp.pixel, {.layer = 9});
            }
            nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -2}));
            next_frame();
            const float left = nnh::gfx3d::to_screen(cam, p, nnh::Eye::Left, slider).pixel.x;
            const float right = nnh::gfx3d::to_screen(cam, p, nnh::Eye::Right, slider).pixel.x;
            const DrawItem2D* items = fake::state().last_frame_items;
            CHECK(fake::state().last_frame_item_count == 2);
            // The separation is the eyes' within half a pixel (Q3's rounding); each eye is off by at most the snap of
            // the position (½) plus the odd pixel the right eye takes (¾): 1.25 px (plan, stage 2 refinements).
            CHECK(std::fabs((items[1].x - items[0].x) - (right - left)) <= 0.5f);
            CHECK(std::fabs(items[0].x - left) <= 1.25f && std::fabs(items[1].x - right) <= 1.25f);
        }
        finish();
    }
}
