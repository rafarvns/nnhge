#include "radio_scene.hpp"

#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

namespace {

nnh::DialogueQueue make_queue() {
    auto q = nnh::DialogueQueue::create({.publish = true, .tag = kTagRadio});
    if (!q) NNH_LOG_ERROR(demo, "radio: %s", q.error().message);
    return q ? static_cast<nnh::DialogueQueue&&>(q.value()) : nnh::DialogueQueue{};
}

constexpr nnh::Rect kBox{8, 164, 304, 52};

} // namespace

RadioScene::RadioScene(Demo& demo) : demo_(demo), queue_(make_queue()) { queue_.bind(*this); }

void RadioScene::on_enter() { start(); }

void RadioScene::start() {
    frame_ = 0;
    idle_frames_ = 0;
    cut_ = false;
    queue_.clear();
    const nnh::Sound* c = demo_.clips;
    queue_.say({.text = "Control, this is Kestrel. Entering the belt now.", .speaker = "Kestrel", .voice = &c[kRadio1], .id = 1});
    queue_.say({.text = "Copy, Kestrel. Keep your speed under two hundred.", .speaker = "Control", .voice = &c[kRadio2], .id = 2});
    queue_.say({.text = "Understood. Sensors are clear for now.", .speaker = "Kestrel", .voice = &c[kRadio3], .id = 3});
    NNH_LOG_INFO(demo, "radio: conversation (line 1 lasts %d frames)", queue_.total());
}

void RadioScene::update() {
    ++frame_;
    if (demo_switch(demo_)) return;
    if (!cut_ && queue_.id() == 2 && queue_.elapsed() == 40) { // an urgent line cuts in: the waiting line 3 is dropped
        cut_ = true;
        queue_.cut({.text = "Contact! Two rocks closing fast, break left!", .speaker = "Control",
                    .voice = &demo_.clips[kUrgent], .id = 9});
        queue_.say({.text = "Breaking left. That was close.", .speaker = "Kestrel", .voice = &demo_.clips[kRadio3], .id = 3});
        queue_.say({.text = "Kestrel, report when you reach the beacon.", .speaker = "Control", .id = 4}); // no voice
        NNH_LOG_INFO(demo, "radio: cut in on line 2 at frame 40");
    }
    if (nnh::input::pressed(nnh::Button::A)) queue_.advance();
    if (nnh::input::pressed(nnh::Button::Y)) return start(); // the conversation again, from its first line
    idle_frames_ = queue_.idle() ? idle_frames_ + 1 : 0;
    if (idle_frames_ == 30) nnh::transition::replace(*demo_.pages, {.effect = nnh::transition::fade()});
}

void RadioScene::draw() {
    using nnh::Screen;
    draw_stars(Screen::Top, frame_, 2);
    const float bob = static_cast<float>((frame_ / 8) % 2);
    nnh::gfx::fill_rect(Screen::Top, {60, 110 + bob, 28, 10}, nnh::rgb(200, 210, 230));
    nnh::gfx::fill_rect(Screen::Top, {88, 113 + bob, 8, 4}, nnh::rgb(255, 160, 60));
    nnh::gfx::draw_text(Screen::Top, {8, 8}, "RADIO", {.color = nnh::rgb(140, 200, 255)});
    nnh::gfx::draw_text(Screen::Bottom, {8, 8}, "A: next line  Y: again\nSELECT: self-check  R: bench", {.color = nnh::colors::gray});
    nnh::gfx::fill_rect(Screen::Bottom, {kBox.x - 4, kBox.y - 4, kBox.w + 8, kBox.h + 8}, nnh::rgb(20, 30, 50));
    nnh::dialogue::draw_subtitle(Screen::Bottom, kBox, queue_);
}
