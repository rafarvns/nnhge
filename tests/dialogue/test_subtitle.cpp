// The ready subtitle (spec 036 FR-12): the speaker on the box's first line, the page that holds the last visible
// character drawn exactly as draw_text draws that window with max_chars, a "more" mark when the page is whole and more
// follow.

#include <vector>

#include "dialogue_fixture.hpp"

using namespace dialogue_test;
using nnh::DialogueQueue;
using nnh::Screen;
using nnh::TextOptions;
using Item = nnh::platform::DrawItem2D;

namespace {

// Eight built-in cells per line at 64 pixels: "aaaa bbbb" | "cccc" | "dddd eeee" ...
constexpr const char* kText = "aaa bbb ccc ddd eee fff ggg hhh";
constexpr nnh::Rect kBox{10, 100, 64, 30}; // the speaker, then two rows

template <typename Fn>
std::vector<Item> drawn(Fn&& fn) {
    frame();
    fn();
    frame();
    const auto& s = fake::state();
    return std::vector<Item>(s.last_frame_items, s.last_frame_items + s.last_frame_item_count);
}

bool same(const std::vector<Item>& a, const std::vector<Item>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i].kind != b[i].kind || a[i].x != b[i].x || a[i].y != b[i].y || a[i].region.x != b[i].region.x ||
            a[i].region.y != b[i].region.y || a[i].w != b[i].w || a[i].color.r != b[i].color.r) {
            return false;
        }
    }
    return true;
}

DialogueQueue fixed_queue() {
    nnh::DialogueDesc d = simple();
    d.pace = nnh::RevealPace::Fixed;
    d.chars_per_frame = 1.0f;
    d.base = nnh::Frames{200};
    return make(d);
}

} // namespace

NNH_TEST(subtitle_page_of_last_visible) {
    start();
    DialogueQueue q = fixed_queue();
    q.say({.text = kText, .speaker = "Ada", .id = 1});
    nnh::TextLine lines[8];
    TextOptions o;
    o.wrap_width = 64;
    const int n = nnh::gfx::measure_lines(kText, o, lines, 8);
    CHECK(n == 4); // "aaa bbb" "ccc ddd" "eee fff" "ggg hhh"
    for (int k : {1, 7, 9, 16, 20, 31}) {
        while (q.visible_chars() < k) q.update();
        CHECK(q.visible_chars() == k);
        const int holder = k - 1 < lines[2].first_char ? (k - 1 < lines[1].first_char ? 0 : 1) : (k - 1 < lines[3].first_char ? 2 : 3);
        const auto subtitle = drawn([&] { nnh::dialogue::draw_subtitle(Screen::Bottom, kBox, q); });
        const auto by_hand = drawn([&] {
            TextOptions s = o;
            s.color = nnh::colors::yellow;
            s.max_lines = 1;
            nnh::gfx::draw_text(Screen::Bottom, {10, 100}, "Ada", s);
            TextOptions t = o;
            t.first_line = holder / 2 * 2;
            t.line_count = 2;
            t.max_chars = k;
            nnh::gfx::draw_text(Screen::Bottom, {10, 110}, kText, t);
            if (k == 16) nnh::gfx::fill_rect(Screen::Bottom, {70, 126, 4, 4}, nnh::colors::white); // page 1 whole, more
        });
        CHECK(same(subtitle, by_hand));
        if (!same(subtitle, by_hand)) std::printf("    K=%d: %zu vs %zu items\n", k, subtitle.size(), by_hand.size());
    }
}

NNH_TEST(subtitle_speaker_and_more_mark) {
    start();
    DialogueQueue q = fixed_queue();
    q.say({.text = kText, .id = 1});
    while (q.visible_chars() < 15) q.update(); // the first page ("aaa bbb" "ccc ddd") whole: characters 0..14
    const auto page = drawn([&] { nnh::dialogue::draw_subtitle(Screen::Bottom, kBox, q); });
    // no speaker: three rows; the first page is three lines, so K = 15 isn't its end: no mark
    CHECK(!page.empty() && page.back().kind == Item::Kind::Sprite);
    nnh::SubtitleStyle st;
    st.show_speaker = false;
    const nnh::Rect two_rows{10, 100, 64, 20};
    const auto marked = drawn([&] { nnh::dialogue::draw_subtitle(Screen::Bottom, two_rows, q, st); });
    CHECK(!marked.empty() && marked.back().kind == Item::Kind::FillRect && marked.back().x == 70.0f && marked.back().y == 116.0f);
    q.update(); // K = 16: the space dropped at the wrap; the page stays
    q.update(); // K = 17: the first character of the next page: no mark
    const auto next = drawn([&] { nnh::dialogue::draw_subtitle(Screen::Bottom, two_rows, q, st); });
    CHECK(!next.empty() && next.back().kind == Item::Kind::Sprite && next.size() == 1);
    DialogueQueue idle = fixed_queue();
    CHECK(drawn([&] { nnh::dialogue::draw_subtitle(Screen::Bottom, kBox, idle); }).empty());
}
