#include "suspend_scene.hpp"

#include <cstdio>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>

namespace {

using nnh::Screen;
namespace music = nnh::music;

constexpr int kCheckFrames = 120;
constexpr int kMustMove = 100;

constexpr const char* kSay[] = {
    "1. Press HOME.\n   Wait a few seconds on the\n   HOME Menu, go back to the game,\n   then press A.",
    "   Listening: does the music\n   go on?",
    "2. Close the lid.\n   Wait a few seconds, open it,\n   then press A.",
    "   Listening: does the music\n   go on?",
    "",
};

double seconds(std::int64_t ns) { return static_cast<double>(ns) / 1e9; }

} // namespace

void SuspendScene::count_warning(nnh::LogLevel level, const char*, void* user) {
    if (level >= nnh::LogLevel::Warn) ++static_cast<SuspendScene*>(user)->warnings_;
}

void SuspendScene::on_enter() {
    step_ = Step::Home;
    frame_ = moved_ = warnings_ = 0;
    away_ns_ = 0;
    failed_ = false;
    last_now_ = nnh::time::now();
    nnh::log::add_sink(count_warning, this);
    if (auto played = music::play("bench/wav32k"); !played) { // streamed: on the 3DS the read-ahead thread reads it
        NNH_LOG_ERROR(demo, "audio suspend: %s", played.error().message);
        failed_ = true;
    }
    music::reset_stream_stats(); // the page's read-ahead numbers
    NNH_LOG_INFO(demo, "audio suspend: started (HOME, then the lid, as the bottom screen says)");
}

void SuspendScene::on_exit() {
    nnh::log::remove_sink(count_warning, this);
    music::stop();
}

void SuspendScene::finish_check(const char* what) {
    const bool ok = music::playing() && moved_ >= kMustMove && warnings_ == 0;
    failed_ = failed_ || !ok;
    NNH_LOG_INFO(demo, "audio suspend: %s away %.2f s, position moved on %d/%d frames, warnings %d: %s", what,
                 seconds(away_ns_), moved_, kCheckFrames, warnings_, ok ? "ok" : "FAIL");
}

void SuspendScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    const nnh::Duration now = nnh::time::now();
    const std::int64_t gap = (now - last_now_).ns;
    last_now_ = now;
    if (gap > away_ns_) away_ns_ = gap;
    const float position = music::position();
    switch (step_) {
    case Step::Home:
    case Step::Sleep:
        if (!nnh::input::pressed(nnh::Button::A)) break;
        step_ = step_ == Step::Home ? Step::CheckHome : Step::CheckSleep;
        frame_ = moved_ = 0;
        break;
    case Step::CheckHome:
    case Step::CheckSleep:
        if (position != last_position_) ++moved_;
        if (++frame_ < kCheckFrames) break;
        finish_check(step_ == Step::CheckHome ? "HOME" : "sleep");
        step_ = step_ == Step::CheckHome ? Step::Sleep : Step::Done;
        away_ns_ = 0;
        if (step_ == Step::Done) NNH_LOG_INFO(demo, "audio suspend: %s", failed_ ? "FAIL" : "PASS");
        break;
    case Step::Done: break;
    }
    last_position_ = position;
}

void SuspendScene::draw() {
    using nnh::gfx::draw_text;
    draw_text(Screen::Top, {200, 8}, "HOME and sleep check",
              {.color = nnh::rgb(255, 210, 80), .scale = 2, .align = nnh::TextAlign::Center, .shadow = true});
    char line[96];
    std::snprintf(line, sizeof line, "Streamed WAV  %.2f s%s", static_cast<double>(music::position()),
                  music::playing() ? "" : "  (stopped)");
    draw_text(Screen::Top, {16, 48}, line);
    const music::StreamStats s = music::stream_stats();
    std::snprintf(line, sizeof line, "read-ahead: %u hits, %u misses, warnings %d", static_cast<unsigned>(s.ahead_hits),
                  static_cast<unsigned>(s.ahead_misses), warnings_);
    draw_text(Screen::Top, {16, 64}, line, {.color = nnh::colors::gray});
    if (step_ == Step::Done) {
        draw_text(Screen::Top, {200, 120}, failed_ ? "FAIL" : "PASS",
                  {.color = failed_ ? nnh::rgb(255, 90, 90) : nnh::rgb(90, 255, 120), .scale = 4,
                   .align = nnh::TextAlign::Center, .shadow = true});
        draw_text(Screen::Bottom, {12, 16}, "Done. START: back.");
        return;
    }
    draw_text(Screen::Bottom, {12, 16}, kSay[static_cast<int>(step_)]);
    if (step_ == Step::CheckHome || step_ == Step::CheckSleep) {
        std::snprintf(line, sizeof line, "   %d/%d frames", frame_, kCheckFrames);
        draw_text(Screen::Bottom, {12, 80}, line);
    }
    draw_text(Screen::Bottom, {12, 220}, "START  back");
}
