// Spec 040 part B fog pixels through core and the fake platform's rasteriser (T9.2; FR-8, AC-5's fog half): a flat
// surface at three distances (its colour, the mix, the fog colour), lit surfaces fogged too, a material that opts out,
// a background draw never fogged, the same picture as before with the fog off.

#include "fog_table.hpp"
#include "gfx3d_fixture.hpp"
#include "presentation_fixture.hpp"

using namespace gfx3d_test;
using namespace presentation_test;
using nnh::Screen;

namespace {

constexpr nnh::Color kFog{100, 150, 200, 255};
constexpr nnh::Color kRed{230, 50, 50, 255};

/// The default camera (at z = 5 looking down −z, planes 0.1..100) with fog from 10 to 30.
void fog_10_30() { nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 10, .end = 30}); }

nnh::Mesh quad(float size) {
    auto r = nnh::make_quad({.size = {size, size}});
    CHECK(r.ok());
    return r ? std::move(r.value()) : nnh::Mesh{};
}

/// A quad facing the camera at view depth `depth`, `x` to the side; @return its centre's pixel.
nnh::Vec2 draw_at(const nnh::Mesh& m, float x, float depth, const nnh::Material3D& material) {
    const nnh::Vec3 p{x, 0, 5 - depth};
    nnh::gfx3d::draw(Screen::Top, m, at(p), {.material = &material});
    return nnh::gfx3d::to_screen(Screen::Top, p).pixel;
}

nnh::Color pixel_at(nnh::Vec2 p) { return fake::pixel_3d(static_cast<int>(p.x), static_cast<int>(p.y)); }

/// What the fog unit's model gives for `c` at view depth `depth` with the 10..30 fog and the default planes.
nnh::Color expected(nnh::Color c, float depth) {
    namespace r3 = nnh::raster3d;
    const r3::FogRange range{10, 30, 0.1f, 100};
    float table[2 * r3::kFogEntries];
    r3::make_fog_table(range, table);
    const float f = r3::fog_factor(table, r3::fog_index(range, depth));
    return {r3::fog_mix(c.r, kFog.r, f), r3::fog_mix(c.g, kFog.g, f), r3::fog_mix(c.b, kFog.b, f), 255};
}

} // namespace

NNH_TEST(fog_flat_surface_at_three_distances) {
    restart_pixels();
    g_a = quad(1), g_b = quad(4), g_c = quad(8);
    next_frame();
    fog_10_30();
    const nnh::Material3D red = unlit(kRed);
    const nnh::Vec2 near_px = draw_at(g_a, -1.5f, 5, red), mid_px = draw_at(g_b, 0, 20, red),
                    far_px = draw_at(g_c, 14, 45, red);
    next_frame();
    CHECK(same(pixel_at(near_px), kRed, 1));                           // before the start: its own colour
    CHECK(same(pixel_at(mid_px), expected(kRed, 20)));                  // the middle: the fog unit's mix
    CHECK(same(pixel_at(mid_px), {165, 100, 125, 255}, 2));             // about half way
    CHECK(same(pixel_at(far_px), kFog));                                // past the end: the fog colour
    release();
}

NNH_TEST(fog_mixes_lit_surfaces_too) {
    restart_pixels();
    g_a = quad(8);
    next_frame();
    fog_10_30();
    const nnh::Material3D lit{.base_color = kRed};
    const nnh::Vec2 p = draw_at(g_a, 0, 40, lit);
    next_frame();
    CHECK(same(pixel_at(p), kFog));
    release();
}

NNH_TEST(material_without_fog_keeps_colour_past_end) {
    restart_pixels();
    g_a = quad(8);
    next_frame();
    fog_10_30();
    nnh::Material3D marker = unlit(kRed);
    marker.fog = false;
    const nnh::Vec2 p = draw_at(g_a, 0, 40, marker);
    next_frame();
    CHECK(same(pixel_at(p), kRed));
    release();
}

NNH_TEST(background_draw_is_never_fogged) {
    restart_pixels();
    g_a = sphere(1, false); // seen from inside
    next_frame();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = kFog, .start = 0.2f, .end = 0.5f});
    nnh::Material3D sky = unlit({20, 40, 160, 255});
    sky.cull_back = false;
    nnh::gfx3d::draw(Screen::Top, g_a, at({}), {.material = &sky, .group = nnh::DrawGroup3D::Background});
    next_frame();
    CHECK(same(fake::pixel_3d(200, 120), {20, 40, 160, 255}));
    release();
}

NNH_TEST(fog_off_draws_the_same_bytes) {
    nnh::Color before[3], after[3];
    for (int run = 0; run < 2; ++run) {
        restart_pixels();
        g_a = quad(1), g_b = quad(4), g_c = quad(8);
        next_frame();
        if (run == 1) nnh::gfx3d::set_fog(Screen::Top, {.enabled = false, .color = kFog, .start = 1, .end = 2});
        const nnh::Material3D lit{.base_color = kRed};
        const nnh::Vec2 p[3] = {draw_at(g_a, -1.5f, 5, lit), draw_at(g_b, 0, 20, lit), draw_at(g_c, 14, 45, lit)};
        next_frame();
        for (int i = 0; i < 3; ++i) (run == 0 ? before : after)[i] = pixel_at(p[i]);
        release();
    }
    for (int i = 0; i < 3; ++i) CHECK(same(before[i], after[i]));
}
