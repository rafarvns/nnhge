// The same pixels (spec 039 FR-4, FR-5; AC-2's unit form): a table of texts drawn once by draw_text and once from a cache,
// each frame drawn into a picture by the test-side compositor (raster2d_fixture.hpp) and compared — the built-in font
// identical everywhere, game fonts equal outside the overlap mask; one entry in two colours and at half opacity equal to
// draw_text with those values, composed once; zoom 2 reported.

#include <cstdio>

#include "cache_fixture.hpp"
#include "raster2d_fixture.hpp"

using namespace cache_test;
using nnh::CachedText;
using nnh::TextCache;

namespace {

constexpr nnh::Color kBackground{20, 30, 40, 255};

struct Case {
    const char* text;
    nnh::TextOptions o;
    nnh::Vec2 at;
};

/// The top screen of a frame drawing `text` with draw_text, and of one drawing it from `cache`.
void pictures(TextCache& cache, const Case& c, raster_test::Picture& glyphs, raster_test::Picture& cached) {
    nnh::TextOptions shape = c.o;
    const CachedText e = cache.add(c.text, shape);
    CHECK(cache.valid(e));
    const auto a = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, c.at, c.text, c.o); });
    const auto b = frame_items([&] { cache.draw(nnh::Screen::Top, e, c.at, c.o); });
    glyphs = raster_test::draw(a, kBackground, c.o.color);
    cached = raster_test::draw(b, kBackground, c.o.color);
    cache.release(e);
}

int run_table(TextCache& cache, const Case* cases, int count, bool expect_empty_mask) {
    int failures = 0;
    for (int i = 0; i < count; ++i) {
        raster_test::Picture g, k;
        pictures(cache, cases[i], g, k);
        const int diff = raster_test::differences(g, k);
        const int mask = raster_test::mask_count(g);
        if (diff != 0 || (expect_empty_mask && mask != 0)) {
            std::printf("    case %d \"%s\": %d pixels differ, mask %d\n", i, cases[i].text, diff, mask);
            ++failures;
        }
        CHECK(cache.stats().fallbacks == 0);
    }
    return failures;
}

} // namespace

NNH_TEST(builtin_table_identical) {
    start_engine();
    TextCache cache = make({.page_size = 512});
    const nnh::Color yellow = nnh::rgb(255, 210, 80), shadow = nnh::rgba(0, 0, 0, 160);
    const Case cases[] = {
        {"Hello, World! 123", {}, {8, 8}},
        {"Ol\xC3\xA1! Cora\xC3\xA7\xC3\xA3o, a\xC3\xA7\xC3\xA3o", {.color = yellow}, {10, 30}},
        {"SCALE 2", {.scale = 2}, {20, 50}},
        {"Scale 3", {.scale = 3, .shadow = true, .shadow_color = shadow}, {20, 80}},
        {"x4", {.color = yellow, .scale = 4, .shadow = true}, {300, 120}},
        {"Shadowed text, with commas; and j/g/q", {.shadow = true}, {8, 180}},
        {"Centred", {.align = nnh::TextAlign::Center, .shadow = true}, {200, 200}},
        {"Right", {.scale = 2, .align = nnh::TextAlign::Right}, {390, 210}},
        {"Two lines\nof text", {.align = nnh::TextAlign::Center}, {100, 150}},
        {"wrapped text that goes on and on across lines", {.shadow = true, .wrap_width = 120}, {250, 20}},
        {"cut text that goes on and on", {.wrap_width = 80, .max_lines = 2}, {250, 80}},
        {"HUD", {.ignore_camera = true}, {4, 4}},
    };
    nnh::gfx::set_camera(nnh::Screen::Top, {{-3, 7}, 1}); // zoom 1: camera-relative draws move, HUD ones don't
    CHECK(run_table(cache, cases, static_cast<int>(sizeof cases / sizeof cases[0]), true) == 0);
}

NNH_TEST(font_table_equal_outside_mask) {
    start_engine();
    add_font("fonts/o", outlined());
    add_font("fonts/l", FontBuilder::latin());
    add_font("fonts/c", cjk());
    nnh::Font o = load("fonts/o"), l = load("fonts/l"), c = load("fonts/c");
    TextCache cache = make({.page_size = 256});
    const nnh::Color out{200, 40, 40, 255}, shadow{0, 0, 0, 180};
    const Case cases[] = {
        {"AVA j?", {.font = o}, {8, 8}},
        {"AVA", {.font = o, .outline_color = out}, {8, 40}},
        {"AVA j", {.scale = 2, .shadow = true, .shadow_color = shadow, .font = o, .outline_color = out}, {60, 40}},
        {"Hello World 2026.", {.font = l}, {8, 80}},
        {"Hello World again and again", {.scale = 2, .font = l, .wrap_width = 90, .max_lines = 3}, {200, 80}},
        {"Centre", {.align = nnh::TextAlign::Center, .shadow = true, .shadow_color = shadow, .font = l}, {200, 200}},
        {"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x80\x80\xE6\x97\xA5\xE6\x9C\xAC", {.font = c}, {8, 140}},
        {"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", {.scale = 3, .font = c, .wrap_width = 40}, {300, 120}},
    };
    CHECK(run_table(cache, cases, static_cast<int>(sizeof cases / sizeof cases[0]), false) == 0);
}

NNH_TEST(overlap_mask_empty_for_builtin) {
    start_engine();
    const auto items = frame_items([&] {
        nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, "MWMW|||###\n@@@%%%", {.scale = 2, .shadow = true});
    });
    CHECK(raster_test::mask_count(raster_test::draw(items, kBackground, nnh::colors::white)) == 0);
}

NNH_TEST(overlap_mask_marks_kerned_pair) {
    start_engine();
    FontBuilder tight = outlined();
    tight.kerns[0].second = -2; // V's first column over A's last
    add_font("fonts/o", tight);
    nnh::Font o = load("fonts/o");
    const auto kerned = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, "AV", {.font = o}); });
    const auto apart = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, "A?", {.font = o}); });
    const raster_test::Picture k = raster_test::draw(kerned, kBackground, nnh::colors::white);
    CHECK(raster_test::mask_count(k) == 9); // A's last column under V's first: 9 rows
    CHECK(raster_test::mask_count(raster_test::draw(apart, kBackground, nnh::colors::white)) == 0);
}

NNH_TEST(two_colours_and_half_alpha_equal_draw_text) {
    start_engine();
    TextCache cache = make();
    const char* text = "Coloured at the draw";
    const CachedText e = cache.add(text, {.shadow = true});
    const int composed = cache.stats().composed_glyphs;
    const nnh::TextOptions looks[] = {{.color = nnh::colors::red, .shadow = true},
                                      {.color = nnh::rgba(0, 255, 0, 128), .shadow = true, .shadow_color = nnh::rgba(0, 0, 80, 64)}};
    for (const nnh::TextOptions& o : looks) {
        const auto a = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {30, 60}, text, o); });
        const auto b = frame_items([&] { cache.draw(nnh::Screen::Top, e, {30, 60}, o); });
        CHECK(raster_test::differences(raster_test::draw(a, kBackground, o.color), raster_test::draw(b, kBackground, o.color)) == 0);
    }
    CHECK(cache.stats().composed_glyphs == composed); // drawn into its page once
}

NNH_TEST(zoom_2_reported) {
    start_engine();
    TextCache cache = make();
    const char* text = "Zoomed text";
    const CachedText e = cache.add(text);
    nnh::gfx::set_camera(nnh::Screen::Top, {{10, 10}, 2});
    const auto a = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {20, 30}, text); });
    const auto b = frame_items([&] { cache.draw(nnh::Screen::Top, e, {20, 30}); });
    const int diff = raster_test::differences(raster_test::draw(a, kBackground, nnh::colors::white),
                                              raster_test::draw(b, kBackground, nnh::colors::white));
    std::printf("    zoom 2: %d pixels differ between glyphs and the cached line (Q10: reported, not promised)\n", diff);
    CHECK(diff >= 0);
}
