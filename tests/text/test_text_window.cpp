// Text drawn in part (spec 036 FR-9 – FR-11, AC-5, D63): a line window draws the whole text's lines moved up, a
// character limit draws a prefix of the whole text's glyph quads, both with the layout of the whole (built-in font, a
// game font, CJK); a window ignores max_lines (no ellipsis); a text drawn whole records what it always did.

#include <cstring>

#include "text_window_fixture.hpp"

using namespace text_window_test;
using nnh::Screen;
using nnh::TextOptions;
namespace gfx = nnh::gfx;

namespace {

constexpr float kX = 12, kY = 20;

std::vector<Item> draw(const char* text, const TextOptions& o) {
    return frame_items([&] { gfx::draw_text(Screen::Top, {kX, kY}, text, o); });
}

TextOptions base(const Case& c) {
    TextOptions o;
    o.font = c.font;
    o.wrap_width = c.wrap;
    return o;
}

/// The reveal unit's characters of `text` (code points but CR and LF) that draw nothing in these fixtures: spaces.
int drawn_among_first(const char* text, int k) {
    int drawn = 0, seen = 0;
    for (const char* p = text; seen < k;) {
        const char32_t c = nnh::detail::next_codepoint(p);
        if (c == 0) break;
        if (c == U'\r' || c == U'\n') continue;
        ++seen;
        drawn += c != U' ' && c != 0x3000 ? 1 : 0;
    }
    return drawn;
}

} // namespace

NNH_TEST(window_lines_2_3_are_whole_text_lines_moved_up) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const auto whole = draw(c.text, base(c));
        TextOptions o = base(c);
        o.first_line = 1;
        o.line_count = 2;
        const auto part = draw(c.text, o);
        std::vector<Item> expected;
        for (const Item& it : whole) {
            const int line = line_of(it, kY, c.line_height);
            if (line == 1 || line == 2) expected.push_back(it);
        }
        CHECK(!expected.empty() && part.size() == expected.size());
        if (part.size() != expected.size()) {
            std::printf("    %s: %zu items, expected %zu\n", c.name, part.size(), expected.size());
            continue;
        }
        for (std::size_t i = 0; i < part.size(); ++i) CHECK(same_item(part[i], expected[i], -static_cast<float>(c.line_height)));
        // centred: each line keeps the whole text's offset for that line
        TextOptions centred = base(c);
        centred.align = nnh::TextAlign::Center;
        const auto whole_c = draw(c.text, centred);
        centred.first_line = 2;
        const auto part_c = draw(c.text, centred);
        std::vector<Item> expected_c;
        for (const Item& it : whole_c) {
            if (line_of(it, kY, c.line_height) >= 2) expected_c.push_back(it);
        }
        CHECK(part_c.size() == expected_c.size());
        for (std::size_t i = 0; i < part_c.size() && i < expected_c.size(); ++i) {
            CHECK(same_item(part_c[i], expected_c[i], -2.0f * static_cast<float>(c.line_height)));
        }
    }
}

NNH_TEST(window_ignores_max_lines_no_ellipsis) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const auto whole = draw(c.text, base(c));
        TextOptions o = base(c);
        o.max_lines = 2;
        const auto cut = draw(c.text, o); // no window: the second line ends with an ellipsis
        o.line_count = 2;
        const auto window = draw(c.text, o);
        std::vector<Item> expected;
        for (const Item& it : whole) {
            if (line_of(it, kY, c.line_height) < 2) expected.push_back(it);
        }
        CHECK(window.size() == expected.size());
        for (std::size_t i = 0; i < window.size() && i < expected.size(); ++i) CHECK(same_item(window[i], expected[i]));
        bool differs = cut.size() != window.size();
        for (std::size_t i = 0; !differs && i < cut.size(); ++i) differs = !same_item(cut[i], window[i]);
        CHECK(differs); // the ellipsis (and the cut it makes room for) is gone from the window
    }
}

NNH_TEST(max_chars_every_k_is_prefix_of_whole) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const auto whole = draw(c.text, base(c));
        const int length = nnh::detail::count_reveal_chars(c.text);
        int bad = 0;
        for (int k = 0; k <= length + 2; ++k) {
            TextOptions o = base(c);
            o.max_chars = k;
            const auto part = draw(c.text, o);
            const std::size_t want = static_cast<std::size_t>(drawn_among_first(c.text, k));
            if (part.size() != want) {
                ++bad;
                continue;
            }
            for (std::size_t i = 0; i < part.size(); ++i) bad += same_item(part[i], whole[i]) ? 0 : 1;
        }
        CHECK(bad == 0);
        if (bad != 0) std::printf("    %s: %d differences\n", c.name, bad);
    }
}

NNH_TEST(max_chars_with_window_page_of_k) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const int length = nnh::detail::count_reveal_chars(c.text);
        for (int k : {length / 2, length / 2 + 1, length}) {
            TextOptions o = base(c);
            o.max_chars = k;
            const auto limited = draw(c.text, o);
            o.first_line = 2;
            o.line_count = 2;
            const auto page = draw(c.text, o);
            std::vector<Item> expected;
            for (const Item& it : limited) {
                const int line = line_of(it, kY, c.line_height);
                if (line == 2 || line == 3) expected.push_back(it);
            }
            CHECK(page.size() == expected.size());
            for (std::size_t i = 0; i < page.size() && i < expected.size(); ++i) {
                CHECK(same_item(page[i], expected[i], -2.0f * static_cast<float>(c.line_height)));
            }
        }
    }
}

NNH_TEST(max_chars_counts_dropped_break_spaces) {
    font_test::start_engine();
    TextOptions o;
    o.wrap_width = 32; // four built-in cells: "aaaa" | "bbbb", the space between them dropped at the break
    o.max_chars = 4;
    CHECK(draw("aaaa bbbb", o).size() == 4);
    o.max_chars = 5; // the dropped space is character 4: nothing more is drawn
    CHECK(draw("aaaa bbbb", o).size() == 4);
    o.max_chars = 6;
    const auto six = draw("aaaa bbbb", o);
    CHECK(six.size() == 5 && six[4].y == kY + 10 && six[4].x == kX);
    o.max_chars = 2; // '\r' and '\n' are not characters
    CHECK(draw("a\r\nb", o).size() == 2);
}

NNH_TEST(whole_text_records_same_draws) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const auto whole = draw(c.text, base(c));
        TextOptions o = base(c);
        o.max_chars = 100000;
        o.line_count = 1000;
        const auto all = draw(c.text, o);
        CHECK(all.size() == whole.size());
        for (std::size_t i = 0; i < all.size() && i < whole.size(); ++i) CHECK(same_item(all[i], whole[i]));
    }
    // the built-in font without wrapping: the spec 005 path and the limited path draw the same quads
    fonts.clear(); // before the restart: a font is freed by the engine that loaded it
    font_test::start_engine();
    const char* text = "Hello,\nworld";
    for (nnh::TextAlign align : {nnh::TextAlign::Left, nnh::TextAlign::Center, nnh::TextAlign::Right}) {
        TextOptions o;
        o.align = align;
        o.shadow = true;
        const auto plain = draw(text, o);
        o.max_chars = 1000;
        const auto limited = draw(text, o);
        CHECK(plain.size() == 22 && limited.size() == plain.size());
        for (std::size_t i = 0; i < plain.size() && i < limited.size(); ++i) CHECK(same_item(plain[i], limited[i]));
        o.max_chars = 3; // shadows come with their glyphs
        CHECK(draw(text, o).size() == 6);
    }
}
