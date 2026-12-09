#pragma once
// Text drawn in part (spec 036 FR-9 – FR-11, D63): the items one frame records on the fake platform, the three fonts the
// tests run over (the built-in font, a baked Latin game font, a CJK game font) and their line heights.

#include <cmath>
#include <vector>

#include "../font/font_load_fixture.hpp"
#include "nnh/font.hpp"
#include "nnh/gfx.hpp"
#include "test.hpp"
#include "text/utf8.hpp"

namespace text_window_test {

using Item = nnh::platform::DrawItem2D;
namespace fake = nnh::platform_fake;

/// The items of one frame that draws `fn`.
template <typename Fn>
std::vector<Item> frame_items(Fn&& fn) {
    CHECK(nnh::frame());
    fn();
    CHECK(nnh::frame());
    const auto& s = fake::state();
    return std::vector<Item>(s.last_frame_items, s.last_frame_items + s.last_frame_item_count);
}

/// Two items equal but for `dy` added to b's y.
inline bool same_item(const Item& a, const Item& b, float dy = 0) {
    return a.kind == b.kind && a.texture == b.texture && a.region.x == b.region.x && a.region.y == b.region.y &&
           a.region.w == b.region.w && a.region.h == b.region.h && a.x == b.x && a.y == b.y + dy && a.w == b.w &&
           a.h == b.h && a.color.a == b.color.a;
}

/// A CJK font: every glyph 10 pixels wide, advancing 10 (as tests/text/test_text_wrap.cpp's).
inline font_test::FontBuilder cjk_font() {
    font_test::FontBuilder b;
    b.page_side = 128;
    b.page_height = 128;
    const char* chars = "あいうえおかきくけこ日本語漢字。、「」ー a";
    int i = 0;
    for (const char* p = chars;;) {
        const char32_t c = nnh::detail::next_codepoint(p);
        if (c == 0) break;
        if (c == U' ') b.glyph(c, 0, 0, 0, 0, 0, 0, 10);
        else b.glyph(c, (i % 12) * 10, (i / 12) * 10, 10, 10, 0, 0, 10);
        ++i;
    }
    b.glyph(0x3000, 0, 0, 0, 0, 0, 0, 10);
    return b;
}

/// One case: a font, a text that wraps into several lines at `wrap`, its line height (pixels at scale 1).
struct Case {
    const char* name;
    nnh::FontRef font;
    const char* text;
    int wrap;
    int line_height;
};

/// The three fonts, loaded into a fresh engine; `fonts` keeps the game fonts alive.
inline std::vector<Case> cases(std::vector<nnh::Font>& fonts) {
    fonts.clear(); // a font is freed by the engine that loaded it: before the restart
    font_test::start_engine();
    font_test::add_font("fonts/latin", font_test::FontBuilder::latin());
    font_test::add_font("fonts/cjk", cjk_font());
    for (const char* path : {"fonts/latin", "fonts/cjk"}) {
        auto f = nnh::load_font(path);
        CHECK(f.ok());
        fonts.push_back(f ? static_cast<nnh::Font&&>(f.value()) : nnh::Font{});
    }
    return {
        {"builtin", nnh::FontRef{}, "The quick brown fox jumps over the lazy dog again and again", 64, 10},
        {"latin", fonts[0], "The quick brown fox jumps over the lazy dog again and again", 60, 20},
        {"cjk", fonts[1], "あいうえおかきくけこ日本語漢字。「あいう」", 30, 20},
    };
}

/// The line an item of a text drawn at y0 is on (a glyph's y offset is below the line height).
inline int line_of(const Item& it, float y0, int line_height) {
    return static_cast<int>(std::floor((it.y - y0) / static_cast<float>(line_height)));
}

} // namespace text_window_test
