// Spec 040 part B fog cases from the review of 2026-12-11 (docs/reviews/2026-12-11-spec-040-part-b.md): the fog's near
// plane in stereo with spec 041's comfort cut (each eye's projection, which the 3DS's depth map follows), fog before
// blending on blended and additive draws, a fog range past the camera's planes, an orthographic camera, and the same
// blended draws with and without fog (AC-5).

#include <cmath>

#include "fog_table.hpp"
#include "gfx3d_fixture.hpp"
#include "presentation_fixture.hpp"

using namespace gfx3d_test;
using namespace presentation_test;
using nnh::Screen;

namespace {

constexpr nnh::Color kFog{100, 150, 200, 255};
constexpr nnh::Color kRed{230, 50, 50, 255};

nnh::Mesh quad(float size) {
    auto r = nnh::make_quad({.size = {size, size}});
    CHECK(r.ok());
    return r ? std::move(r.value()) : nnh::Mesh{};
}

/// What the fog unit's model gives for `c` at view depth `depth` with `range`.
nnh::Color model(nnh::Color c, const nnh::raster3d::FogRange& range, float depth) {
    namespace r3 = nnh::raster3d;
    float table[2 * r3::kFogEntries];
    r3::make_fog_table(range, table);
    const float f = r3::fog_factor(table, r3::fog_index(range, depth));
    return {r3::fog_mix(c.r, kFog.r, f), r3::fog_mix(c.g, kFog.g, f), r3::fog_mix(c.b, kFog.b, f), c.a};
}

/// The last frame's first begin_3d call.
const nnh::platform::Pass3D& first_pass() {
    const fake::Fake3D& l = fake::pass3d_log();
    for (int i = 0; i < l.last_frame_call_count && i < fake::kMaxRecorded3D; ++i)
        if (l.last_frame_calls[i].kind == 'b') return l.last_frame_calls[i].pass;
    static const nnh::platform::Pass3D none{};
    CHECK(false);
    return none;
}

/// A perspective projection's near plane (core's OpenGL matrices, column-major), as the 3DS backend derives it.
float projection_near(const float p[16]) { return p[14] / (p[10] - 1.0f); }

/// The alpha modes of the last frame's draws.
int alpha_modes(std::uint8_t* out, int capacity) {
    const nnh::platform::Draw3D* d[8];
    const int n = last_draws(d, 8);
    for (int i = 0; i < n && i < capacity; ++i) out[i] = d[i]->material.alpha;
    return n;
}

} // namespace

NNH_TEST(stereo_fog_near_is_the_eyes_near_with_a_comfort_cut) {
    restart_pixels(1.0f);
    g_a = quad(12);
    next_frame();
    nnh::Camera3D cam;
    cam.stereo.max_pop_out = 1; // the cut near the focal plane (5)
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30});
    const nnh::Material3D red = unlit(kRed);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, 5 - 20.0f}), {.material = &red});
    next_frame();
    const nnh::platform::Pass3D& p = first_pass();
    const float eye_near = projection_near(p.projection);
    CHECK(eye_near > 2); // the comfort cut moved it
    CHECK(p.fog && std::fabs(p.fog_near - eye_near) < eye_near * 1e-4f && p.fog_far == cam.far_plane);
    CHECK(p.fog_near == nnh::gfx3d::comfort_depth(cam, 1.0f)); // the cut itself, as make_eyes used it
    // The rasteriser reads its table at the same near plane it was made for, so its pixel follows the model at any
    // near; the 3DS's depth map follows the projection: only pass.fog_near equal to the eye's near keeps them together.
    const nnh::Color want = model(kRed, {10, 30, eye_near, cam.far_plane}, 20);
    CHECK(same(fake::pixel_3d(0, 200, 120), want, 1));
    CHECK(same(fake::pixel_3d(1, 200, 120), want, 1));
    release();
}

NNH_TEST(mono_fog_near_is_the_cameras_near) {
    restart_pixels();
    g_a = quad(4);
    next_frame();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30});
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -15}));
    next_frame();
    CHECK(first_pass().fog_near == nnh::Camera3D{}.near_plane);
    release();
}

NNH_TEST(fog_comes_before_the_blend_on_blended_and_additive_draws) {
    const nnh::raster3d::FogRange range{10, 30, 0.1f, 100};
    const nnh::Color fogged = model(kRed, range, 20);
    for (const nnh::AlphaMode mode : {nnh::AlphaMode::Blend, nnh::AlphaMode::Add}) {
        nnh::Color seen[2];
        for (int run = 0; run < 2; ++run) { // 0: fogged; 1: no fog, the fogged colour drawn as is
            restart_pixels();
            g_a = quad(4);
            next_frame();
            if (run == 0) nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30});
            const nnh::Color base = run == 0 ? kRed : fogged;
            const nnh::Material3D m = unlit({base.r, base.g, base.b, 128}, mode);
            nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -15}), {.material = &m});
            next_frame();
            seen[run] = fake::pixel_3d(200, 120);
            release();
        }
        CHECK(same(seen[0], seen[1]));
        CHECK(seen[0].r < fogged.r); // blended over the black clear, not the fog colour itself
    }
}

NNH_TEST(fog_range_past_the_planes) {
    restart_pixels();
    g_a = quad(4);
    next_frame();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 0.05f, .end = 200});
    const nnh::Material3D red = unlit(kRed);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -15}), {.material = &red});
    next_frame();
    const nnh::Color want = model(kRed, {0.05f, 200, 0.1f, 100}, 20);
    CHECK(same(fake::pixel_3d(200, 120), want));
    CHECK(want.r < kRed.r && want.b > kRed.b); // part way: neither the colour nor the fog
    release();
}

NNH_TEST(fog_with_an_orthographic_camera) {
    restart_pixels();
    g_a = quad(4);
    next_frame();
    nnh::Camera3D cam;
    cam.projection = nnh::Projection::Orthographic;
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30});
    const nnh::Material3D red = unlit(kRed);
    nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -15}), {.material = &red});
    next_frame();
    CHECK(first_pass().fog_near == cam.near_plane && first_pass().fog_far == cam.far_plane);
    CHECK(same(fake::pixel_3d(200, 120), model(kRed, {10, 30, cam.near_plane, cam.far_plane}, 20)));
    release();
}

NNH_TEST(fog_keeps_the_blended_draws_the_same) {
    std::uint8_t modes[2][8] = {};
    int counts[2] = {};
    for (int run = 0; run < 2; ++run) {
        restart_pixels();
        g_a = quad(4);
        next_frame();
        if (run == 1) nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30});
        const nnh::Material3D opaque = unlit(kRed), glass = unlit({0, 0, 255, 128}, nnh::AlphaMode::Blend),
                              glow = unlit({0, 255, 0, 255}, nnh::AlphaMode::Add);
        nnh::gfx3d::draw(Screen::Top, g_a, at({-2, 0, -15}), {.material = &opaque});
        nnh::gfx3d::draw(Screen::Top, g_a, at({0, 0, -10}), {.material = &glass});
        nnh::gfx3d::draw(Screen::Top, g_a, at({2, 0, -5}), {.material = &glow});
        nnh::gfx3d::draw(Screen::Top, g_a, at({0, 2, -20}), {.material = &opaque, .fade_start = 5, .fade_end = 40});
        next_frame();
        counts[run] = alpha_modes(modes[run], 8);
        release();
    }
    CHECK(counts[0] == 4 && counts[1] == 4);
    for (int i = 0; i < 4; ++i) CHECK(modes[0][i] == modes[1][i]);
}
