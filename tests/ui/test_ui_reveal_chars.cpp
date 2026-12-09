// Ui::set_reveal_chars (spec 036 FR-11, AC-5, D63): a wrapping label revealing K characters in the text's own unit
// records the glyph quads of gfx::draw_text with the same text, width and max_chars = K, for every K, with the built-in
// font and a game font; set_reveal keeps counting drawn cells.

#include "../text/text_window_fixture.hpp"
#include "nnh/ui.hpp"
#include "ui_fixture.hpp"

using nnh::Screen;
using nnh::Ui;
using nnh::UiWidget;
using namespace text_window_test;

namespace {

/// Every K: the label's quads equal draw_text's. @return the number of K that differ.
int compare_every_k(nnh::FontRef font, const char* text, int width) {
    Ui ui = ui_test::make({.widgets = 8, .styles = 2});
    nnh::UiStyle st;
    st.padding[0] = st.padding[1] = st.padding[2] = st.padding[3] = 0;
    if (!font.builtin()) {
        st.text.font = nnh::UiFont::Slot0;
        ui.set_font(0, font);
    }
    const nnh::UiStyleId style = ui.add_style(st);
    const UiWidget l = ui.label(ui.root(Screen::Top), {.text = text, .style = style, .layout = {.width = width}, .wrap = true});
    const nnh::UiRect r = ui.rect(l);
    const int length = nnh::detail::count_reveal_chars(text);
    int bad = 0;
    for (int k = 0; k <= length + 1; ++k) {
        ui.set_reveal_chars(l, k);
        const auto label = frame_items([&] { ui.draw(); });
        nnh::TextOptions o;
        o.font = font;
        o.wrap_width = width;
        o.max_chars = k;
        const auto direct = frame_items([&] {
            nnh::gfx::draw_text(Screen::Top, {static_cast<float>(r.x), static_cast<float>(r.y)}, text, o);
        });
        bool same = label.size() == direct.size();
        for (std::size_t i = 0; same && i < label.size(); ++i) same = same_item(label[i], direct[i]);
        if (!same) {
            ++bad;
            if (bad == 1) std::printf("    K=%d: label %zu items, draw_text %zu\n", k, label.size(), direct.size());
        }
    }
    return bad;
}

} // namespace

NNH_TEST(label_reveal_chars_records_draw_text_quads) {
    std::vector<nnh::Font> fonts;
    const std::vector<Case> all = cases(fonts);
    for (const Case& c : all) {
        const int bad = compare_every_k(c.font, c.text, c.wrap);
        CHECK(bad == 0);
        if (bad != 0) std::printf("    %s: %d values of K differ\n", c.name, bad);
    }
    // spaces dropped at a wrap count in the text's unit: "aaaa bbbb" at four cells, K = 5 shows "aaaa" only
    fonts.clear(); // before the restart: a font is freed by the engine that loaded it
    font_test::start_engine();
    CHECK(compare_every_k(nnh::FontRef{}, "aaaa bbbb cc", 32) == 0);
}

NNH_TEST(set_reveal_unchanged) {
    ui_test::restart();
    Ui ui = ui_test::make({.widgets = 8, .styles = 2});
    nnh::UiStyle st;
    st.padding[0] = st.padding[1] = st.padding[2] = st.padding[3] = 0;
    const UiWidget l = ui.label(ui.root(Screen::Top),
                                {.text = "aaaa bbbb", .style = ui.add_style(st), .layout = {.width = 32}, .wrap = true});
    ui.set_reveal(l, 5); // drawn cells: "aaaa" and one "b"
    CHECK(ui.revealed(l) == 5);
    ui.set_reveal_chars(l, 5); // the text's unit: "aaaa" and the dropped space
    CHECK(ui.revealed(l) == 4);
    ui.set_reveal_chars(l, 100);
    CHECK(ui.revealed(l) == 8 && ui.fully_shown(l));
    ui.set_reveal_chars(l, -3);
    CHECK(ui.revealed(l) == 0);
}
