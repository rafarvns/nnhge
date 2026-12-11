#include "suspend_scene.hpp"

#include <cstdio>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>

namespace {

using nnh::Screen;
namespace music = nnh::music;

constexpr int kVerifyFrames = 420; // both tracks loop by then (WAV ~360 frames, Ogg 16 kHz ~361)
constexpr const char* kVerifyTracks[] = {"bench/wav32k", "bench/ogg16k"};
constexpr int kVerifyCount = 2;
constexpr int kCheckFrames = 120;
constexpr int kMustMove = 100;
constexpr int kSleeps = 3;

double seconds(std::int64_t ns) { return static_cast<double>(ns) / 1e9; }

} // namespace

void SuspendScene::count_warning(nnh::LogLevel level, const char*, void* user) {
    if (level >= nnh::LogLevel::Warn) ++static_cast<SuspendScene*>(user)->warnings_;
}

void SuspendScene::on_enter() {
    step_ = Step::Verify;
    sleeps_ = frame_ = moved_ = warnings_ = 0;
    away_ns_ = 0;
    failed_ = false;
    last_now_ = nnh::time::now();
    nnh::log::add_sink(count_warning, this);
    music::set_read_ahead_check(true); // for the tracks played from now on (Debug and Development builds)
    NNH_LOG_INFO(demo, "audio verify: started (the read-ahead's bytes, two tracks)");
    start_verify(0);
}

void SuspendScene::on_exit() {
    nnh::log::remove_sink(count_warning, this);
    music::stop();
    music::set_read_ahead_check(false);
}

void SuspendScene::start_verify(int track) {
    track_ = track;
    frame_ = 0;
    if (auto played = music::play(kVerifyTracks[track]); !played) {
        NNH_LOG_ERROR(demo, "audio verify: %s", played.error().message);
        failed_ = true;
    }
    music::reset_stream_stats();
}

void SuspendScene::finish_verify() {
    const music::StreamStats s = music::stream_stats();
    const bool reads_ahead = s.ahead_hits + s.ahead_misses > 0;
    const bool ok = music::playing() && warnings_ == 0 &&
                    (!reads_ahead || (s.ahead_checked > 0 && s.ahead_mismatches == 0 && s.ahead_misses <= 1));
    failed_ = failed_ || !ok;
    NNH_LOG_INFO(demo, "audio verify: %s hits %u misses %u checked %u mismatches %u%s: %s", kVerifyTracks[track_],
                 static_cast<unsigned>(s.ahead_hits), static_cast<unsigned>(s.ahead_misses),
                 static_cast<unsigned>(s.ahead_checked), static_cast<unsigned>(s.ahead_mismatches),
                 reads_ahead ? "" : " (no read-ahead here)", ok ? "ok" : "FAIL");
    if (track_ + 1 < kVerifyCount) return start_verify(track_ + 1);
    step_ = Step::Verified; // the verdict next frame: a script expects one line per frame
}

void SuspendScene::start_suspend() {
    NNH_LOG_INFO(demo, "audio verify: %s", failed_ ? "FAIL" : "PASS");
    if (auto played = music::play("bench/wav32k"); !played) { // what plays across HOME and sleep
        NNH_LOG_ERROR(demo, "audio suspend: %s", played.error().message);
        failed_ = true;
    }
    music::reset_stream_stats();
    step_ = Step::Home;
    NNH_LOG_INFO(demo, "audio suspend: started (HOME, then the lid three times, as the bottom screen says)");
}

void SuspendScene::start_check() {
    step_ = step_ == Step::Home ? Step::CheckHome : Step::CheckSleep;
    frame_ = moved_ = 0;
    base_ = music::stream_stats();
    reads_ahead_ = base_.ahead_hits + base_.ahead_misses > 0;
}

void SuspendScene::finish_check() {
    const music::StreamStats s = music::stream_stats();
    const unsigned hits = s.ahead_hits - base_.ahead_hits;
    const unsigned misses = s.ahead_misses - base_.ahead_misses;
    const bool ahead_ok = !reads_ahead_ || (hits > 0 && misses <= 1 && s.ahead_mismatches == 0);
    const bool ok = music::playing() && moved_ >= kMustMove && warnings_ == 0 && ahead_ok;
    failed_ = failed_ || !ok;
    char what[24]; // "sleep " + any int: GCC 13's -Wformat-truncation counts 11 digits
    if (step_ == Step::CheckHome) std::snprintf(what, sizeof what, "HOME");
    else std::snprintf(what, sizeof what, "sleep %d", sleeps_ + 1);
    NNH_LOG_INFO(demo, "audio suspend: %s away %.2f s, position moved on %d/%d frames, hits +%u misses +%u, warnings %d: %s",
                 what, seconds(away_ns_), moved_, kCheckFrames, hits, misses, warnings_, ok ? "ok" : "FAIL");
    if (step_ == Step::CheckSleep) ++sleeps_;
    step_ = sleeps_ < kSleeps ? Step::Sleep : Step::Done;
    away_ns_ = 0;
    if (step_ == Step::Done) NNH_LOG_INFO(demo, "audio suspend: %s", failed_ ? "FAIL" : "PASS");
}

void SuspendScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    const nnh::Duration now = nnh::time::now();
    const std::int64_t gap = (now - last_now_).ns;
    last_now_ = now;
    if (gap > away_ns_) away_ns_ = gap;
    const float position = music::position();
    switch (step_) {
    case Step::Verify:
        if (++frame_ >= kVerifyFrames) finish_verify();
        break;
    case Step::Verified: start_suspend(); break;
    case Step::Home:
    case Step::Sleep:
        if (nnh::input::pressed(nnh::Button::A)) start_check();
        break;
    case Step::CheckHome:
    case Step::CheckSleep:
        if (position != last_position_) ++moved_;
        if (++frame_ >= kCheckFrames) finish_check();
        break;
    case Step::Done: break;
    }
    last_position_ = position;
}

void SuspendScene::draw() {
    // Every scene on the stack draws (the speech page below too): this page covers both screens on a high layer, so it
    // is all the maintainer sees. One instruction at a time, large, on the bottom screen; the verdict large on top.
    using nnh::gfx::draw_text;
    constexpr int kCover = 12;
    constexpr int kText = 13;
    const nnh::Color back = nnh::rgb(16, 20, 34);
    nnh::gfx::fill_rect(Screen::Top, {0, 0, 400, 240}, back, {.layer = kCover});
    nnh::gfx::fill_rect(Screen::Bottom, {0, 0, 320, 240}, back, {.layer = kCover});
    draw_text(Screen::Top, {200, 12}, "Read-ahead check",
              {.color = nnh::rgb(255, 210, 80), .scale = 2, .align = nnh::TextAlign::Center, .layer = kText});
    char line[112];
    const music::StreamStats s = music::stream_stats();
    std::snprintf(line, sizeof line, "music %.2f s%s   hits %u  misses %u  wrong %u",
                  static_cast<double>(music::position()), music::playing() ? "" : " (stopped)",
                  static_cast<unsigned>(s.ahead_hits), static_cast<unsigned>(s.ahead_misses),
                  static_cast<unsigned>(s.ahead_mismatches));
    draw_text(Screen::Top, {200, 216}, line, {.color = nnh::colors::gray, .align = nnh::TextAlign::Center, .layer = kText});
    if (step_ == Step::Done || failed_) {
        draw_text(Screen::Top, {200, 96}, failed_ ? "FAIL" : "PASS",
                  {.color = failed_ ? nnh::rgb(255, 90, 90) : nnh::rgb(90, 255, 120), .scale = 6,
                   .align = nnh::TextAlign::Center, .layer = kText});
    }
    switch (step_) {
    case Step::Verify:
    case Step::Verified:
        std::snprintf(line, sizeof line, "Checking.\nPlease wait.\n\n%d of %d", track_ + 1, kVerifyCount);
        break;
    case Step::Home: std::snprintf(line, sizeof line, "Press HOME.\nWait 3 s.\nCome back.\nPress A."); break;
    case Step::Sleep:
        std::snprintf(line, sizeof line, "Close the lid\n(%d of %d).\nWait 3 s.\nOpen it.\nPress A.", sleeps_ + 1,
                      kSleeps);
        break;
    case Step::CheckHome:
    case Step::CheckSleep:
        std::snprintf(line, sizeof line, "Listening.\nWait.\n\n%d%%", frame_ * 100 / kCheckFrames);
        break;
    case Step::Done: std::snprintf(line, sizeof line, "Done.\nSTART: back."); break;
    }
    draw_text(Screen::Bottom, {16, 24}, line, {.scale = 2, .layer = kText});
}
