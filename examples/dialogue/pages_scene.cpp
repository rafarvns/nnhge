#include "pages_scene.hpp"

#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

namespace {

constexpr nnh::Rect kBox{100, 70, 200, 40}; // the speaker, then three rows of the built-in font
constexpr const char* kText =
    "The beacon is an old relay from the first survey. Its light turns every four seconds; dock on the side that "
    "faces the sun, where the rocks are thinnest. Keep this channel open until you are inside the ring.";

nnh::DialogueQueue make_queue() {
    auto q = nnh::DialogueQueue::create(
        {.pace = nnh::RevealPace::Fixed, .chars_per_frame = 1.0f, .publish = true, .tag = kTagPages});
    if (!q) NNH_LOG_ERROR(demo, "pages: %s", q.error().message);
    return q ? static_cast<nnh::DialogueQueue&&>(q.value()) : nnh::DialogueQueue{};
}

/// The page draw_subtitle shows (the same rule): the line of the last visible character, in pages of `rows` lines.
int page_of(const nnh::DialogueQueue& q, int rows, int& pages) {
    nnh::TextLine lines[32];
    const int n = nnh::gfx::measure_lines(q.text(), {.wrap_width = static_cast<int>(kBox.w)}, lines, 32);
    pages = (n + rows - 1) / rows;
    int holder = 0;
    while (holder + 1 < n && lines[holder + 1].first_char <= q.visible_chars() - 1) ++holder;
    return holder / rows;
}

} // namespace

PagesScene::PagesScene(Demo& demo) : demo_(demo), queue_(make_queue()) { queue_.bind(*this); }

void PagesScene::on_enter() {
    idle_frames_ = 0;
    page_ = -1;
    queue_.say({.text = kText, .speaker = "Control", .duration = nnh::Frames{330}, .id = 20});
    NNH_LOG_INFO(demo, "pages: page (%d characters, %d frames)", queue_.text_chars(), queue_.total());
}

void PagesScene::update() {
    if (demo_switch(demo_)) return;
    if (nnh::input::pressed(nnh::Button::A)) queue_.advance();
    if (queue_.showing()) {
        int pages = 0;
        const int page = page_of(queue_, 3, pages);
        if (page != page_) NNH_LOG_INFO(demo, "pages: page %d of %d", page + 1, pages);
        page_ = page;
    }
    idle_frames_ = queue_.idle() ? idle_frames_ + 1 : 0;
    if (idle_frames_ == 30) nnh::transition::replace(*demo_.cutscene, {.effect = nnh::transition::fade()});
}

void PagesScene::draw() {
    using nnh::Screen;
    draw_stars(Screen::Top, 0, 0);
    nnh::gfx::draw_text(Screen::Top, {8, 8}, "PAGES", {.color = nnh::rgb(140, 200, 255)});
    nnh::gfx::fill_rect(Screen::Top, {kBox.x - 6, kBox.y - 6, kBox.w + 12, kBox.h + 12}, nnh::rgb(30, 26, 48));
    nnh::gfx::draw_rect(Screen::Top, {kBox.x - 6, kBox.y - 6, kBox.w + 12, kBox.h + 12}, nnh::rgb(120, 110, 170));
    nnh::dialogue::draw_subtitle(Screen::Top, kBox, queue_);
    nnh::gfx::draw_text(Screen::Bottom, {8, 8}, "A: whole, then next\nSELECT: self-check  R: bench",
                        {.color = nnh::colors::gray});
}
