// Drawing cached texts (spec 039 FR-3, FR-5, FR-8, FR-9, FR-11; AC-1, AC-5, AC-6): one sprite per line and layer at the
// position of the line's first glyph as draw_text records it, with alignment, layer, camera and ignore_camera honoured;
// windows of lines; a character limit by glyphs; misuse; the frame's counts.

#include <cstring>
#include <string>

#include "cache_fixture.hpp"

using namespace cache_test;
using nnh::CachedText;
using nnh::TextCache;

namespace {

/// 3 lines, 94 visible characters (no spaces).
const char* kThreeLines = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345\nabcdefghijklmnopqrstuvwxyz6789!\n#$%&()*+-/:;<=>?@[]^_{|}~ABCDEF";

TextCache g_cache;
CachedText g_entry;

std::vector<Item> sprites_only(const std::vector<Item>& items) {
    std::vector<Item> out;
    for (const Item& it : items)
        if (it.kind == Item::Kind::Sprite) out.push_back(it);
    return out;
}

/// The first glyph sprite of each line (by y, then x) among draw_text's sprites of one colour.
std::vector<Item> line_starts(const std::vector<Item>& items, nnh::Color color) {
    std::vector<Item> starts;
    for (const Item& it : items) {
        if (it.kind != Item::Kind::Sprite || !same_color(it.color, color)) continue;
        bool placed = false;
        for (Item& s : starts) {
            if (s.y != it.y) continue;
            if (it.x < s.x) s = it;
            placed = true;
        }
        if (!placed) starts.push_back(it);
    }
    return starts;
}

} // namespace

NNH_TEST(three_lines_94_chars_3_quads) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add(kThreeLines);
    const auto cached = frame_items([&] { c.draw(nnh::Screen::Top, e, {8, 8}); });
    const auto glyphs = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {8, 8}, kThreeLines); });
    CHECK(sprites_only(cached).size() == 3);
    CHECK(sprites_only(glyphs).size() == 94);
}

NNH_TEST(positions_equal_glyph_line_origins) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add(kThreeLines, {.scale = 2});
    for (nnh::TextAlign align : {nnh::TextAlign::Left, nnh::TextAlign::Center, nnh::TextAlign::Right}) {
        const nnh::TextOptions o{.scale = 2, .align = align};
        const auto cached = sprites_only(frame_items([&] { c.draw(nnh::Screen::Top, e, {200, 20}, o); }));
        const auto starts = line_starts(frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {200, 20}, kThreeLines, o); }),
                                        nnh::colors::white);
        CHECK(cached.size() == 3 && starts.size() == 3);
        for (std::size_t i = 0; i < cached.size() && i < starts.size(); ++i) {
            CHECK(cached[i].x == starts[i].x && cached[i].y == starts[i].y);
            CHECK(cached[i].h == starts[i].h); // 8 rows × 2
        }
    }
}

NNH_TEST(align_layer_camera_as_draw_text) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add("CAMERA");
    nnh::gfx::set_camera(nnh::Screen::Bottom, {{30, -12}, 1});
    for (bool hud : {false, true}) {
        const nnh::TextOptions o{.align = nnh::TextAlign::Right, .layer = 9, .ignore_camera = hud};
        const auto cached = sprites_only(frame_items([&] { c.draw(nnh::Screen::Bottom, e, {120, 40}, o); }));
        const auto glyphs = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Bottom, {120, 40}, "CAMERA", o); });
        const auto starts = line_starts(glyphs, nnh::colors::white);
        CHECK(cached.size() == 1 && starts.size() == 1);
        if (cached.size() != 1 || starts.size() != 1) continue;
        CHECK(cached[0].x == starts[0].x && cached[0].y == starts[0].y);
        CHECK(cached[0].layer == 9 && cached[0].w == 48 && cached[0].h == 8);
    }
    CHECK(std::string(fake::state().last_frame_calls).find('B') != std::string::npos);
}

NNH_TEST(shadow_two_quads_outline_three) {
    start_engine();
    add_font("fonts/o", outlined());
    nnh::Font o = load("fonts/o");
    TextCache c = make();
    const nnh::Color shadow{1, 2, 3, 200}, outline{4, 5, 6, 255};
    const CachedText s = c.add("AB\nC", {.shadow = true});
    const auto shadowed = sprites_only(frame_items([&] {
        c.draw(nnh::Screen::Top, s, {10, 10}, {.color = nnh::colors::red, .shadow = true, .shadow_color = shadow});
    }));
    CHECK(shadowed.size() == 4); // two lines, two layers
    if (shadowed.size() == 4) {
        CHECK(same_color(shadowed[0].color, shadow) && same_color(shadowed[1].color, nnh::colors::red));
        CHECK(shadowed[0].x == shadowed[1].x + 1 && shadowed[0].y == shadowed[1].y + 1);
    }
    const CachedText t = c.add("AVA", {.shadow = true, .font = o, .outline_color = outline});
    const auto three = sprites_only(frame_items([&] {
        c.draw(nnh::Screen::Top, t, {10, 40}, {.shadow = true, .shadow_color = shadow, .font = o, .outline_color = outline});
    }));
    CHECK(three.size() == 3);
    if (three.size() == 3) {
        CHECK(same_color(three[0].color, shadow) && same_color(three[1].color, outline));
        CHECK(same_color(three[2].color, nnh::colors::white));
    }
}

NNH_TEST(window_lines_3_4_two_quads_at_line_0) {
    start_engine();
    TextCache c = make();
    const char* text = "line one here\nline two here\nline three\nline four\nline five\nline six";
    const CachedText e = c.add(text);
    CHECK(c.line_count(e) == 6);
    const nnh::TextOptions window{.first_line = 2, .line_count = 2};
    const auto cached = sprites_only(frame_items([&] { c.draw(nnh::Screen::Top, e, {16, 100}, window); }));
    const auto starts = line_starts(frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {16, 100}, text, window); }),
                                    nnh::colors::white);
    CHECK(cached.size() == 2 && starts.size() == 2);
    if (cached.size() == 2) {
        CHECK(cached[0].y == 100 && cached[1].y == 110);
        CHECK(cached[0].w == 10 * 8 && cached[1].w == 9 * 8); // "line three", "line four"
    }
    for (std::size_t i = 0; i < cached.size() && i < starts.size(); ++i) CHECK(cached[i].x == starts[i].x && cached[i].y == starts[i].y);
}

NNH_TEST(max_chars_draws_glyphs) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add("TYPEWRITER");
    const auto items = sprites_only(frame_items([&] { c.draw(nnh::Screen::Top, e, {0, 0}, {.max_chars = 5}); }));
    CHECK(items.size() == 5);
    CHECK(c.stats().fallbacks == 0); // a line coming in isn't a fallback
}

NNH_TEST(shape_mismatch_asserts) {
    start_engine();
    g_cache = make();
    g_entry = g_cache.add("SHAPE", {.scale = 2});
    CHECK(nnh::frame());
    CHECK(crashes([] { g_cache.draw(nnh::Screen::Top, g_entry, {0, 0}, {.scale = 3}); }) == nnh::build::kAssertsEnabled);
    g_cache = TextCache{};
}

NNH_TEST(stale_draws_nothing_and_asserts) {
    start_engine();
    g_cache = make();
    g_entry = g_cache.add("GONE");
    g_cache.release(g_entry);
    CHECK(nnh::frame());
    CHECK(crashes([] { g_cache.draw(nnh::Screen::Top, g_entry, {0, 0}); }) == nnh::build::kAssertsEnabled);
    if constexpr (!nnh::build::kAssertsEnabled) {
        CHECK(nnh::frame());
        CHECK(fake::state().last_frame_item_count == 0);
    }
    g_cache = TextCache{};
}

NNH_TEST(stats_quads_and_glyphs) {
    start_engine();
    TextCache c = make();
    const CachedText e = c.add(kThreeLines, {.shadow = true});
    frame_items([&] { c.draw(nnh::Screen::Top, e, {8, 8}, {.shadow = true}); });
    CHECK(c.stats().quads_last_frame == 6);
    CHECK(c.stats().glyphs_last_frame == 188);
    const CachedText plain = c.add(kThreeLines);
    frame_items([&] { c.draw(nnh::Screen::Top, plain, {8, 8}); });
    CHECK(c.stats().quads_last_frame == 3 && c.stats().glyphs_last_frame == 94);
}
