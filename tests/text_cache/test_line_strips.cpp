// A text's lines as strips (spec 039 FR-2, FR-4; plan "How an entry is made"): each line's glyph strip is the bounding
// box of the glyph sprites draw_text records for it (and the outline strip of its outline sprites), for the built-in
// font, a kerned game font with outlines, a CJK font and the ellipsis; lines as draw_text wraps them.

#include <climits>

#include "cache_fixture.hpp"
#include "text/font_resolve.hpp"
#include "text_cache/line_strips.hpp"

using namespace cache_test;
using nnh::detail::LineStrip;

namespace {

struct Box {
    int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN, n = 0;
    void add(int x, int y, int w, int h) {
        x0 = x < x0 ? x : x0, y0 = y < y0 ? y : y0;
        x1 = x + w > x1 ? x + w : x1, y1 = y + h > y1 ? y + h : y1;
        ++n;
    }
};

std::vector<LineStrip> strips_of(const char* text, const nnh::TextOptions& shape, nnh::detail::StripScan* scan = nullptr) {
    std::vector<LineStrip> out;
    const nnh::detail::TextFace face = nnh::detail::face_for(shape.font, shape.scale);
    const auto s = nnh::detail::scan_strips(face, text, shape, shape.outline_color.a > 0, [&](const LineStrip& l) { out.push_back(l); });
    if (scan != nullptr) *scan = s;
    return out;
}

/// One line's strips equal the boxes of draw_text's glyph and outline sprites (drawn at the origin, scale 1).
void check_single_line(const char* text, nnh::TextOptions shape) {
    const nnh::Color outline{9, 9, 9, 255};
    if (shape.outline_color.a > 0) shape.outline_color = outline;
    const auto items = frame_items([&] { nnh::gfx::draw_text(nnh::Screen::Top, {0, 0}, text, shape); });
    Box glyphs, outlines;
    for (const Item& it : items) {
        if (it.kind != Item::Kind::Sprite) continue;
        Box& b = same_color(it.color, outline) ? outlines : glyphs;
        b.add(static_cast<int>(it.x), static_cast<int>(it.y), static_cast<int>(it.w), static_cast<int>(it.h));
    }
    const auto strips = strips_of(text, shape);
    const int expected = (glyphs.n > 0 ? 1 : 0) + (outlines.n > 0 ? 1 : 0);
    CHECK(static_cast<int>(strips.size()) == expected);
    for (const LineStrip& s : strips) {
        const Box& b = s.layer == nnh::detail::kLayerGlyph ? glyphs : outlines;
        CHECK(s.line == 0 && s.pieces == b.n);
        CHECK(s.x == b.x0 && s.y == b.y0 && s.w == b.x1 - b.x0 && s.h == b.y1 - b.y0);
        if (s.x != b.x0 || s.y != b.y0 || s.w != b.x1 - b.x0 || s.h != b.y1 - b.y0)
            std::printf("    \"%s\": strip %d,%d %dx%d, sprites %d,%d %dx%d\n", text, s.x, s.y, s.w, s.h, b.x0, b.y0,
                        b.x1 - b.x0, b.y1 - b.y0);
    }
}

} // namespace

NNH_TEST(strip_is_union_of_draw_text_glyphs) {
    start_engine();
    add_font("fonts/o", outlined());
    add_font("fonts/c", cjk());
    add_font("fonts/l", FontBuilder::latin());
    nnh::Font o = load("fonts/o"), c = load("fonts/c"), l = load("fonts/l");
    check_single_line("Hello, World!", {});
    check_single_line("A b\xC3\xA9", {.scale = 1});
    check_single_line("AVA j?", {.font = o});
    check_single_line("AVA j", {.font = o, .outline_color = {0, 0, 0, 255}});
    check_single_line("\xE6\x97\xA5\xE6\x9C\xAC\xE3\x80\x80\xE8\xAA\x9E", {.font = c});
    check_single_line("Hello world again", {.font = l, .wrap_width = 50, .max_lines = 1}); // cut: the ellipsis
    check_single_line("Zz9.", {.font = l});
}

NNH_TEST(wrap_and_max_lines_same_lines) {
    start_engine();
    add_font("fonts/l", FontBuilder::latin());
    nnh::Font l = load("fonts/l");
    const char* text = "The quick brown fox jumps over the lazy dog and keeps running far away";
    const nnh::TextOptions shapes[] = {{.wrap_width = 60}, {.font = l, .wrap_width = 70}, {.font = l, .wrap_width = 70, .max_lines = 3},
                                       {.wrap_width = 100, .max_lines = 2}};
    for (const nnh::TextOptions& shape : shapes) {
        nnh::detail::StripScan scan;
        const auto strips = strips_of(text, shape, &scan);
        CHECK(scan.lines == nnh::gfx::measure_lines(text, shape));
        CHECK(static_cast<int>(strips.size()) == scan.lines);
        for (int i = 0; i < static_cast<int>(strips.size()); ++i) CHECK(strips[static_cast<std::size_t>(i)].line == i);
    }
}

NNH_TEST(empty_line_no_strip) {
    start_engine();
    nnh::detail::StripScan scan;
    const auto strips = strips_of("A\n\n  \nB", {}, &scan);
    CHECK(scan.lines == 4);
    CHECK(strips.size() == 2);
    if (strips.size() == 2) CHECK(strips[0].line == 0 && strips[1].line == 3);
}

NNH_TEST(outline_strip_separate) {
    start_engine();
    add_font("fonts/o", outlined());
    nnh::Font o = load("fonts/o");
    const auto plain = strips_of("AV", {.font = o});
    const auto outlined_strips = strips_of("AV", {.font = o, .outline_color = {0, 0, 0, 255}});
    CHECK(plain.size() == 1);
    CHECK(outlined_strips.size() == 2);
    if (outlined_strips.size() == 2) {
        CHECK(outlined_strips[0].layer == nnh::detail::kLayerGlyph && outlined_strips[1].layer == nnh::detail::kLayerOutline);
        CHECK(outlined_strips[1].x == -1 && outlined_strips[1].y == 1 && outlined_strips[1].w == 16);
        CHECK(outlined_strips[1].pieces == 2);
    }
}

NNH_TEST(box_flagged) {
    start_engine();
    FontBuilder b = outlined();
    b.no_replacement = true;
    add_font("fonts/n", b);
    add_font("fonts/col", colour()); // every font added before any is loaded: adding one restarts the engine
    nnh::Font n = load("fonts/n");
    nnh::detail::StripScan scan;
    strips_of("A\xE2\x82\xAC", {.font = n}, &scan); // U+20AC isn't in the font, nor a replacement: the hollow box
    CHECK(scan.box);
    strips_of("AV", {.font = n}, &scan);
    CHECK(!scan.box);
    nnh::Font col = load("fonts/col");
    strips_of("Ab", {.font = col}, &scan);
    CHECK(scan.colour);
}
