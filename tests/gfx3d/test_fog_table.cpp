// Spec 040 part B (T9.1; FR-8, FR-11, FR-15, AC-5, AC-12): the shared fog table and its reading as the 3DS fog unit
// does, the console spike's probes (T8.4), fog and saturation settings and their checks, and what the pass sends:
// with fog on an opaque draw stays opaque and in the opaque group.

#include <cmath>
#include <cstdlib>

#include "fog_table.hpp"
#include "gfx3d/draw_options_check.hpp"
#include "gfx3d/gfx3d_state.hpp"
#include "gfx3d/pass3d.hpp"
#include "gfx3d_fixture.hpp"

using namespace gfx3d_test;
using nnh::Screen;
namespace r3 = nnh::raster3d;

namespace {

/// The console spike's setup (spec 040 T8.4): planes 0.5..50, fog 8..40.
constexpr r3::FogRange kSpike{8.0f, 40.0f, 0.5f, 50.0f};

nnh::Color fogged(const float* table, nnh::Color c, nnh::Color fog, float depth) {
    const float f = r3::fog_factor(table, r3::fog_index(kSpike, depth));
    return {r3::fog_mix(c.r, fog.r, f), r3::fog_mix(c.g, fog.g, f), r3::fog_mix(c.b, fog.b, f), 255};
}

bool within(nnh::Color a, nnh::Color b, int t) {
    return std::abs(a.r - b.r) <= t && std::abs(a.g - b.g) <= t && std::abs(a.b - b.b) <= t;
}

nnh::Mesh g_cube;

} // namespace

NNH_TEST(table_linear_start_end) {
    float t[2 * r3::kFogEntries];
    r3::make_fog_table(kSpike, t);
    // Entry i at depth 0.5 + i × 49.5/128: entries up to depth 8 are 1, from depth 40 on 0, linear between.
    CHECK(t[0] == 1.0f && t[19] == 1.0f);         // depth 7.85
    CHECK(t[103] == 0.0f && t[127] == 0.0f);      // depth 40.3, 49.6
    const float d60 = 0.5f + 60.0f * 49.5f / 128.0f; // 23.70
    CHECK(std::fabs(t[60] - (40.0f - d60) / 32.0f) < 1e-6f);
    for (int i = 0; i < r3::kFogEntries - 1; ++i) CHECK(t[r3::kFogEntries + i] == t[i + 1] - t[i]);
    // Read back as the fog unit stores it (11-bit values, 13-bit differences, linear between entries): within 1/128 of
    // the linear fog everywhere, the entries holding the start and the end included.
    for (float d = 0.5f; d < 50.0f; d += 0.37f)
        CHECK(std::fabs(r3::fog_factor(t, r3::fog_index(kSpike, d)) - r3::linear_fog(kSpike, d)) < 1.0f / 128.0f);
}

NNH_TEST(fog_table_reads_the_console_spike_probes_within_one) {
    float t[2 * r3::kFogEntries];
    r3::make_fog_table(kSpike, t);
    const nnh::Color fog{190, 200, 220, 255};
    // What the Old 3DS XL read (2026-12-11, spikes.nnhs) for each probe's colour and depth.
    CHECK(within(fogged(t, {230, 50, 50, 255}, fog, 4), {230, 50, 50, 255}, 1));
    CHECK(within(fogged(t, {40, 200, 60, 255}, fog, 24), {114, 199, 139, 255}, 1));
    CHECK(within(fogged(t, {50, 80, 230, 255}, fog, 46), {190, 200, 220, 255}, 1));
    CHECK(within(fogged(t, {235, 235, 235, 255}, fog, 12), {228, 229, 232, 255}, 1));
    CHECK(within(fogged(t, {220, 40, 200, 255}, fog, 30), {198, 149, 212, 255}, 1));
}

NNH_TEST(fog_table_rebuilds_only_for_a_new_range) {
    r3::FogTable cache;
    const float* a = cache.for_range(kSpike);
    CHECK(a[0] == 1.0f && cache.made);
    r3::FogRange other = kSpike;
    other.start = 0, other.end = 1; // entry 0 at depth 0.5: half fogged
    CHECK(cache.for_range(other)[0] == 0.5f && cache.for_range(other)[2] == 0.0f);
    CHECK(cache.range == other);
    CHECK(cache.for_range(kSpike)[0] == 1.0f); // and back
}

NNH_TEST(fog_end_before_start_asserts) {
    restart();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .start = 5, .end = 20});
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .start = 9, .end = 9}); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .start = 9, .end = 2}); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .end = INFINITY}); }));
    const nnh::Fog3D kept = nnh::gfx3d::fog(Screen::Top);
    CHECK(kept.enabled && kept.start == 5 && kept.end == 20);
    nnh::shutdown();
}

NNH_TEST(fog_and_saturation_default_off) {
    restart();
    CHECK(!nnh::gfx3d::fog(Screen::Top).enabled);
    CHECK(nnh::gfx3d::saturation(Screen::Top) == 1.0f);
    nnh::gfx3d::set_saturation(Screen::Top, 0.25f);
    CHECK(nnh::gfx3d::saturation(Screen::Top) == 0.25f);
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_saturation(Screen::Top, 1.5f); }));
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::set_saturation(Screen::Top, NAN); }));
    CHECK(nnh::gfx3d::saturation(Screen::Top) == 0.25f);
    nnh::shutdown();
    restart(); // a new init starts from the defaults again
    CHECK(nnh::gfx3d::saturation(Screen::Top) == 1.0f);
    nnh::shutdown();
}

NNH_TEST(draw_saturation_out_of_range_asserts) {
    CHECK(nnh::detail::draw_options_problem({.saturation = 0}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.saturation = 1}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.saturation = -1}) == nullptr);
    CHECK(nnh::detail::draw_options_problem({.saturation = 1.01f}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.saturation = -0.5f}) != nullptr);
    CHECK(nnh::detail::draw_options_problem({.saturation = NAN}) != nullptr);
    restart();
    g_cube = cube();
    next_frame();
    CHECK(asserts_or_is_ignored([] { nnh::gfx3d::draw(Screen::Top, g_cube, at({}), {.saturation = 2}); }));
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 0);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(fog_keeps_opaque_in_opaque_group) {
    for (int on = 0; on < 2; ++on) {
        restart();
        g_cube = cube();
        next_frame();
        if (on == 1) nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .color = {9, 8, 7, 255}, .start = 2, .end = 6});
        const nnh::Material3D sky{.fog = false};
        nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -1}));
        nnh::gfx3d::draw(Screen::Top, g_cube, at({1, 0, -2}), {.material = &sky});
        next_frame();
        const nnh::platform::Draw3D* d[2];
        CHECK(last_draws(d, 2) == 2);
        CHECK(d[0]->material.alpha == 0 && d[1]->material.alpha == 0); // opaque, in call order
        CHECK(d[0]->material.fog && !d[1]->material.fog);
        const fake::Fake3D& l = fake::pass3d_log();
        bool found = false;
        for (int i = 0; i < l.last_frame_call_count && i < fake::kMaxRecorded3D; ++i) {
            const fake::Fake3DCall& c = l.last_frame_calls[i];
            if (c.kind != 'b') continue;
            found = true;
            CHECK(c.pass.fog == (on == 1));
            if (on == 1) {
                const nnh::Camera3D cam = nnh::gfx3d::camera(Screen::Top);
                CHECK(c.pass.fog_start == 2 && c.pass.fog_end == 6 && c.pass.fog_color.r == 9);
                CHECK(c.pass.fog_near == cam.near_plane && c.pass.fog_far == cam.far_plane);
            }
        }
        CHECK(found);
        g_cube.reset();
        nnh::shutdown();
    }
}

NNH_TEST(saturation_resolved_per_draw_with_screen_default) {
    restart();
    g_cube = cube();
    next_frame();
    nnh::gfx3d::set_saturation(Screen::Top, 0.5f);
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -1}));
    nnh::gfx3d::draw(Screen::Top, g_cube, at({1, 0, -1}), {.saturation = 1});
    nnh::gfx3d::draw(Screen::Top, g_cube, at({-1, 0, -1}), {.saturation = 0});
    next_frame();
    const nnh::platform::Draw3D* d[3];
    CHECK(last_draws(d, 3) == 3);
    CHECK(d[0]->saturation == 128 && d[1]->saturation == 255 && d[2]->saturation == 0);
    nnh::gfx3d::set_saturation(Screen::Top, 1);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(background_draw_never_fogged) {
    restart();
    g_cube = cube();
    next_frame();
    nnh::gfx3d::set_fog(Screen::Top, {.enabled = true, .start = 1, .end = 2});
    nnh::gfx3d::draw(Screen::Top, g_cube, at({0, 0, -3}), {.group = nnh::DrawGroup3D::Background});
    next_frame();
    const nnh::platform::Draw3D* d[1];
    CHECK(last_draws(d, 1) == 1);
    CHECK(!d[0]->material.fog && d[0]->depth == 1);
    g_cube.reset();
    nnh::shutdown();
}

NNH_TEST(billboards_of_another_saturation_or_fog_split_a_batch) {
    restart();
    CHECK(nnh::gfx3d::reserve_billboards(16).ok());
    next_frame();
    const nnh::Material3D plain{.lit = false}, no_fog{.lit = false, .fog = false};
    const nnh::Billboard b{.size = {0.4f, 0.4f}, .material = &plain};
    nnh::Billboard c = b;
    c.material = &no_fog;
    for (int i = 0; i < 4; ++i) nnh::gfx3d::draw_billboard(Screen::Top, b, {.saturation = i < 2 ? 1.0f : 0.0f});
    nnh::gfx3d::draw_billboard(Screen::Top, c, {.saturation = 0});
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 5 && nnh::gfx3d::stats().submissions == 3);
    const nnh::platform::Draw3D* d[3];
    CHECK(last_draws(d, 3) == 3);
    CHECK(d[0]->saturation == 255 && d[1]->saturation == 0 && d[1]->material.fog && !d[2]->material.fog);
    nnh::shutdown();
}

NNH_TEST(billboards_at_the_screens_saturation_and_at_1_join) {
    restart();
    CHECK(nnh::gfx3d::reserve_billboards(16).ok());
    next_frame();
    const nnh::Material3D plain{.lit = false};
    const nnh::Billboard b{.size = {0.4f, 0.4f}, .material = &plain};
    for (int i = 0; i < 4; ++i) nnh::gfx3d::draw_billboard(Screen::Top, b, {.saturation = i % 2 == 0 ? -1.0f : 1.0f});
    next_frame();
    CHECK(nnh::gfx3d::stats().draws == 4 && nnh::gfx3d::stats().submissions == 1); // both are 255
    nnh::shutdown();
}

NNH_TEST(saturation_byte_rounds_as_floor_of_half_up) {
    bool same = true;
    for (int i = 0; i <= 1 << 20; ++i) { // every 2^-20 step of 0..1, the record's value and the screen's
        const float s = static_cast<float>(i) / static_cast<float>(1 << 20);
        const auto want = static_cast<std::uint8_t>(std::floor(s * 255.0f + 0.5f));
        same = same && nnh::detail::saturation_byte(s, 0.25f) == want && nnh::detail::saturation_byte(-1, s) == want;
    }
    CHECK(same);
    CHECK(nnh::detail::saturation_byte(0.5f, 1) == 128 && nnh::detail::saturation_byte(-1, 0) == 0);
    CHECK(nnh::detail::saturation_byte(2, 0) == 255 && nnh::detail::saturation_byte(-1, -3) == 0); // clamped
}
