#pragma once
// The text cache tests' engine (spec 039): font_test's engine on the fake platform with fonts in its assets, a cache made
// with checks, the items one frame records, fixture fonts (kerned, outlined, CJK, a colour BMFont), misuse runs.

#include <cstdio>
#include <vector>

#include "../font/font_load_fixture.hpp"
#include "crash/crash_internal.hpp"
#include "nnh/build.hpp"
#include "nnh/font.hpp"
#include "nnh/gfx.hpp"
#include "nnh/text_cache.hpp"
#include "test.hpp"

namespace cache_test {

using namespace font_test;
namespace fake = nnh::platform_fake;
using Item = nnh::platform::DrawItem2D;

inline nnh::TextCache make(const nnh::TextCacheDesc& d = {}) {
    auto c = nnh::TextCache::create(d);
    CHECK(c.ok());
    if (!c) std::printf("    TextCache::create: %s\n", c.error().message);
    return c ? static_cast<nnh::TextCache&&>(c.value()) : nnh::TextCache{};
}

inline nnh::Font load(const char* path) {
    auto f = nnh::load_font(path);
    CHECK(f.ok());
    if (!f) std::printf("    load_font(%s): %s\n", path, f.error().message);
    return f ? static_cast<nnh::Font&&>(f.value()) : nnh::Font{};
}

/// The items of one frame that runs `fn` (a frame begins, fn records, the next frame() submits it).
template <typename Fn>
std::vector<Item> frame_items(Fn&& fn) {
    CHECK(nnh::frame());
    fn();
    CHECK(nnh::frame());
    const auto& s = fake::state();
    return std::vector<Item>(s.last_frame_items, s.last_frame_items + s.last_frame_item_count);
}

/// A Latin font with a kerned pair (A, V) and outlines on 'A' and 'V' (outlines one pixel larger all round).
inline FontBuilder outlined() {
    FontBuilder b;
    b.page_side = 64;
    b.page_height = 64;
    b.glyph(U' ', 0, 0, 0, 0, 0, 0, 4);
    b.glyph(U'A', 0, 0, 7, 9, 0, 2, 8).outline(0, 20, 9, 11, -1, 1);
    b.glyph(U'V', 8, 0, 7, 9, 0, 2, 8).outline(10, 20, 9, 11, -1, 1);
    b.glyph(U'?', 16, 0, 5, 9, 1, 2, 6);
    b.glyph(U'j', 24, 0, 4, 11, -1, 4, 4);
    b.glyph(0x2026, 32, 0, 7, 9, 0, 2, 9);
    b.kern(U'A', U'V', -1);
    return b;
}

/// A CJK font: three ideographs in 12 × 12 cells, an ideographic space.
inline FontBuilder cjk() {
    FontBuilder b;
    b.size = 12, b.line_height = 14, b.ascent = 11, b.descent = -2;
    b.glyph(0x3000, 0, 0, 0, 0, 0, 0, 12);
    b.glyph(0x65E5, 0, 0, 12, 12, 0, 1, 12).glyph(0x672C, 12, 0, 12, 12, 0, 1, 12).glyph(0x8A9E, 24, 0, 12, 12, 0, 1, 12);
    b.glyph(U'?', 36, 0, 6, 12, 0, 1, 7);
    return b;
}

/// A pre-coloured BMFont (RGBA pages).
inline FontBuilder colour() {
    FontBuilder b = FontBuilder::latin();
    b.colour = true;
    return b;
}

/// Runs `fn`; true when it ended in the crash screen (an assert).
inline bool crashes(void (*fn)()) {
    nnh::detail::crash_install();
    return fake::run_expecting_crash(fn);
}

inline bool same_color(nnh::Color a, nnh::Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

/// Sprites of `items` with colour `c`.
inline int count_color(const std::vector<Item>& items, nnh::Color c) {
    int n = 0;
    for (const Item& it : items) n += it.kind == Item::Kind::Sprite && same_color(it.color, c) ? 1 : 0;
    return n;
}

} // namespace cache_test
