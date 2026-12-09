// gfx::measure_lines and measure_text with a window (spec 036 FR-9, AC-5, D63): one record per wrapped line, agreeing
// with measure_chars' rows and with the quads draw_text records; the first character of a line counts the spaces dropped
// at a wrap; the count goes on beyond the capacity; a window measures its own lines.

#include "text_window_fixture.hpp"

using namespace text_window_test;
using nnh::TextLine;
using nnh::TextOptions;
namespace gfx = nnh::gfx;

namespace {

TextOptions base(const Case& c) {
    TextOptions o;
    o.font = c.font;
    o.wrap_width = c.wrap;
    return o;
}

} // namespace

NNH_TEST(lines_agree_with_measure_chars_rows) {
    std::vector<nnh::Font> fonts;
    for (const Case& c : cases(fonts)) {
        const TextOptions o = base(c);
        TextLine lines[32];
        const int n = gfx::measure_lines(c.text, o, lines, 32);
        CHECK(n > 2 && n <= 32);
        nnh::TextCaret carets[128];
        const int chars = gfx::measure_chars(c.text, o, carets, 128);
        int drawn = 0; // characters of the lines (spaces at a wrap aside)
        for (int i = 0; i < n; ++i) drawn += lines[i].chars;
        CHECK(drawn == chars);
        // every caret's line holds its byte
        int bad = 0;
        for (int k = 0; k < chars; ++k) {
            const TextLine& l = lines[carets[k].line];
            bad += carets[k].byte >= l.byte && carets[k].byte < l.byte + l.bytes ? 0 : 1;
        }
        CHECK(bad == 0);
        // and the drawn quads sit on as many rows
        const auto items = frame_items([&] { gfx::draw_text(nnh::Screen::Top, {0, 0}, c.text, o); });
        int last = 0;
        for (const Item& it : items) last = line_of(it, 0, c.line_height) > last ? line_of(it, 0, c.line_height) : last;
        CHECK(last + 1 == n);
    }
}

NNH_TEST(lines_first_char_counts_break_spaces) {
    font_test::start_engine();
    TextOptions o;
    o.wrap_width = 32;
    TextLine l[4];
    CHECK(gfx::measure_lines("aaaa bbbb\ncc", o, l, 4) == 3);
    CHECK(l[0].byte == 0 && l[0].bytes == 4 && l[0].first_char == 0 && l[0].chars == 4);
    CHECK(l[1].byte == 5 && l[1].bytes == 4 && l[1].first_char == 5 && l[1].chars == 4); // the space is char 4
    CHECK(l[2].byte == 10 && l[2].first_char == 9 && l[2].chars == 2);                    // '\n' is not a char
}

NNH_TEST(lines_count_beyond_capacity) {
    font_test::start_engine();
    TextOptions o;
    o.wrap_width = 8; // one built-in cell: one line per character
    TextLine l[2];
    CHECK(gfx::measure_lines("abcdef", o, l, 2) == 6);
    CHECK(l[1].byte == 1 && l[1].first_char == 1);
    CHECK(gfx::measure_lines("abcdef", o) == 6); // no records
    CHECK(gfx::measure_lines("", o) == 0 && gfx::measure_lines(nullptr, o) == 0);
    o.max_lines = 2; // applied without a window ...
    CHECK(gfx::measure_lines("abcdef", o) == 2);
    o.first_line = 1; // ... not with one
    CHECK(gfx::measure_lines("abcdef", o) == 6);
}

NNH_TEST(measure_text_window_box) {
    font_test::start_engine();
    TextOptions o;
    o.wrap_width = 32;
    const char* text = "aa bbbb c\ndddd";
    CHECK(gfx::measure_text(text, o).y == 40.0f); // "aa" "bbbb" "c" "dddd"
    o.first_line = 1;
    o.line_count = 2;
    const nnh::Vec2 page = gfx::measure_text(text, o);
    CHECK(page.x == 32.0f && page.y == 20.0f); // "bbbb" "c"
    o.max_chars = 3; // ignored: the box doesn't grow while a line comes in
    CHECK(gfx::measure_text(text, o).x == 32.0f);
    o.first_line = 3;
    o.line_count = 0;
    CHECK(gfx::measure_text(text, o).y == 10.0f);
    // measure_chars ignores the window: the whole text's carets
    nnh::TextCaret carets[16];
    CHECK(gfx::measure_chars(text, o, carets, 16) == 11); // the spaces dropped at the wraps have none
}
