#include "cutscene_scene.hpp"

#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/transition.hpp>

namespace {

constexpr nnh::Rect kBox{8, 172, 304, 52};

nnh::DialogueQueue make_queue() {
    auto q = nnh::DialogueQueue::create({.publish = true, .tag = kTagCutscene});
    if (!q) NNH_LOG_ERROR(demo, "cutscene: %s", q.error().message);
    return q ? static_cast<nnh::DialogueQueue&&>(q.value()) : nnh::DialogueQueue{};
}

} // namespace

CutsceneScene::CutsceneScene(Demo& demo) : demo_(demo), queue_(make_queue()) {
    queue_.bind(*this);
    mode_.bind(*this);
    started_ = nnh::events::subscribe<nnh::CinematicStarted>(
        [](const nnh::CinematicStarted&) { NNH_LOG_INFO(demo, "cutscene: started"); });
    ended_ = nnh::events::subscribe<nnh::CinematicEnded>(
        [](const nnh::CinematicEnded&) { NNH_LOG_INFO(demo, "cutscene: ended"); });
}

void CutsceneScene::on_enter() {
    frame_ = 0;
    over_ = skipping_ = false;
    mode_.begin({.queue = &queue_, .tag = 1});
    const nnh::Sound* c = demo_.clips;
    queue_.say({.text = "Tower, Kestrel. Beacon in sight, requesting docking.", .speaker = "Kestrel", .voice = &c[kPilot], .id = 30});
    queue_.say({.text = "Kestrel, cleared to dock at ring two. Welcome home.", .speaker = "Tower", .voice = &c[kTower], .id = 31});
    queue_.say({.text = "Docking now. Kestrel out.", .speaker = "Kestrel", .id = 32});
}

void CutsceneScene::finish(const char* how) {
    queue_.clear();
    mode_.end();
    over_ = true;
    NNH_LOG_INFO(demo, "cutscene: over (%s)", how);
}

void CutsceneScene::update() {
    ++frame_;
    if (mode_.skip_requested() && !skipping_) { // the game's skip: a fade, the change while covered
        skipping_ = true;
        mode_.clear_skip();
        NNH_LOG_INFO(demo, "cutscene: skip requested");
        if (!nnh::transition::cover({.out = nnh::Frames{20}, .in = nnh::Frames{20},
                                     .on_covered = [this] { finish("skipped"); }})) {
            finish("skipped");
        }
    }
    if (!over_ && !skipping_ && queue_.idle()) finish("played");
    if (over_ && !mode_.active() && mode_.progress() == 0.0f) {
        if (demo_switch(demo_)) return;
        if (nnh::input::pressed(nnh::Button::A)) nnh::transition::replace(*demo_.radio, {.effect = nnh::transition::fade()});
    }
}

void CutsceneScene::draw() {
    using nnh::Screen;
    draw_stars(Screen::Top, frame_, 1);
    const float dock = 300.0f;
    const float x = over_ ? dock : 40.0f + static_cast<float>(frame_ < 500 ? frame_ : 500) * 0.5f;
    nnh::gfx::fill_rect(Screen::Top, {dock + 30, 80, 40, 80}, nnh::rgb(90, 100, 120));    // the station
    nnh::gfx::fill_rect(Screen::Top, {x < dock ? x : dock, 115, 28, 10}, nnh::rgb(200, 210, 230)); // the ship
    mode_.draw();
    nnh::gfx::fill_rect(Screen::Bottom, {kBox.x - 4, kBox.y - 4, kBox.w + 8, kBox.h + 8}, nnh::rgb(20, 30, 50));
    nnh::dialogue::draw_subtitle(Screen::Bottom, kBox, queue_);
    const char* hint = mode_.active() ? "A: next line  START: skip" : (over_ ? "The end. A: again" : "");
    nnh::gfx::draw_text(Screen::Bottom, {8, 8}, hint, {.color = nnh::colors::gray});
}
