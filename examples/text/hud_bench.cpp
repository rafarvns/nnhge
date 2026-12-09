// The HUD bench (spec 039 AC-9, AC-10): a bottom-screen HUD of ten labels (about 200 static characters) and a score and a
// timer (20 characters that change every frame, always by glyphs), drawn for 600 frames in blocks of 60 by glyphs and
// cached. Logged: the time to cache the labels, each mode's recording time and its "gfx submit" (Development builds), the
// gain a frame, and 60 Hz. On the console (Development) the gain is judged: 1 ms or more a frame (AC-10; run pending).

#include <cstdio>
#include <cstring>
#include <utility>

#include <nnh/build.hpp>
#include <nnh/gfx.hpp>
#include <nnh/profile.hpp>
#include <nnh/system.hpp>
#include <nnh/time.hpp>

#include "text_demo.hpp"

namespace {

constexpr int kFrames = 600;
constexpr int kBlock = 60;

const char* const kLabels[kHudLabels] = { // 10 × 20 characters
    "SHIELD GENERATOR: OK", "WEAPON: PULSE LASERS", "MISSILES ARMED: FOUR", "NAVIGATION: SECTOR 7",
    "COMMS: TOWER ONLINE!", "HULL INTEGRITY: 92 %", "CARGO: 3 CONTAINERS.", "FUEL: RESERVE TANK 2",
    "AUTOPILOT IS STANDBY", "RADAR: TWO CONTACTS!",
};

double since_ms(nnh::Duration start) { return static_cast<double>((nnh::time::now() - start).ns) / 1e6; }

/// The previous frame's time in every scope called `name` (Development builds; 0 elsewhere).
double scope_ms(const char* name) {
    nnh::profile::ScopeStats scopes[nnh::profile::kMaxScopes];
    const int n = nnh::profile::slowest(scopes, nnh::profile::kMaxScopes);
    double ms = 0;
    for (int i = 0; i < n; ++i)
        if (std::strcmp(scopes[i].name, name) == 0) ms += static_cast<double>(scopes[i].total.ns) / 1e6;
    return ms;
}

nnh::Vec2 label_at(int i) { return {8, static_cast<float>(36 + i * 20)}; }

constexpr nnh::TextOptions kLabel{.color = nnh::Color{170, 220, 255, 255}, .shadow = true};

} // namespace

bool hud_open(HudBench& b) {
    auto made = nnh::TextCache::create({.entries = kHudLabels, .lines = kHudLabels});
    if (!made) return false;
    b.cache = std::move(made.value());
    int chars = 0;
    const nnh::Duration start = nnh::time::now();
    for (int i = 0; i < kHudLabels; ++i) b.labels[i] = b.cache.add(kLabels[i], kLabel);
    b.compose_ms = since_ms(start);
    for (const char* l : kLabels) chars += static_cast<int>(std::strlen(l));
    b.frame = 0;
    b.late[0] = b.late[1] = 0;
    for (int m = 0; m < 2; ++m) b.record[m] = b.submit[m] = 0, b.frames[m] = 0;
    b.open = true;
    NNH_LOG_INFO(demo, "text bench: start (%d frames; caching %d characters took %.3f ms)", kFrames, chars, b.compose_ms);
    return true;
}

bool hud_frame(HudBench& b) {
    const int k = b.frame++;
    const int mode = (k / kBlock) & 1; // 0 glyphs, 1 cached
    if (k > 0 && nnh::time::delta().ns > 17'500'000) ++b.late[((k - 1) / kBlock) & 1]; // the previous frame's
    if (k > 1) b.submit[((k - 1) / kBlock) & 1] += scope_ms("gfx submit"); // the previous frame's submit
    const nnh::Duration start = nnh::time::now();
    for (int i = 0; i < kHudLabels; ++i) {
        if (mode == 1) b.cache.draw(nnh::Screen::Bottom, b.labels[i], label_at(i), kLabel);
        else nnh::gfx::draw_text(nnh::Screen::Bottom, label_at(i), kLabels[i], kLabel);
    }
    char score[24]; // 20 characters that change every frame: glyphs in both modes
    std::snprintf(score, sizeof score, "SCORE %07d", k * 37);
    nnh::gfx::draw_text(nnh::Screen::Bottom, {6, 8}, score, {.color = nnh::colors::yellow, .scale = 2});
    std::snprintf(score, sizeof score, "T %02d:%02d", (k / 60) / 60, (k / 60) % 60);
    nnh::gfx::draw_text(nnh::Screen::Bottom, {314, 12}, score, {.color = nnh::colors::yellow, .align = nnh::TextAlign::Right});
    b.record[mode] += since_ms(start);
    ++b.frames[mode];
    if (b.frame < kFrames) return true;
    const double g = b.frames[0], c = b.frames[1];
    const double glyphs = (b.record[0] + b.submit[0]) / g, cached = (b.record[1] + b.submit[1]) / c;
    NNH_LOG_INFO(demo, "text bench: glyphs record %.4f ms submit %.4f ms; cached record %.4f ms submit %.4f ms", b.record[0] / g,
                 b.submit[0] / g, b.record[1] / c, b.submit[1] / c);
    NNH_LOG_INFO(demo, "text bench: gain %.4f ms a frame (target on the Old 3DS: 1 ms or more)", glyphs - cached);
    // 60 Hz as the dialogue bench judges it: at most 1 % of the frames over 17.5 ms (the Old 3DS's first console run
    // had 4 of 600 and failed the old zero rule); the split by mode shows which half the late frames came from.
    const int late = b.late[0] + b.late[1];
    if (nnh::build::flavor() != nnh::build::Flavor::Development) {
        NNH_LOG_INFO(demo, "text bench: not judged (%s build; %d late frames)", nnh::build::flavor_name(), late);
    } else if (late <= kFrames / 100) {
        NNH_LOG_INFO(demo, "text bench: 60 Hz (%d late frames of %d: glyphs %d, cached %d)", late, kFrames, b.late[0],
                     b.late[1]);
    } else {
        NNH_LOG_ERROR(demo, "text bench: FAIL (%d late frames of %d: glyphs %d, cached %d)", late, kFrames, b.late[0],
                      b.late[1]);
    }
    // AC-10: the gain is judged on the console only (a PC's frame says nothing about the Old 3DS's), in Development
    const bool console = std::strcmp(nnh::system::info().name, "Nintendo 3DS") == 0;
    if (nnh::build::flavor() == nnh::build::Flavor::Development && console) {
        if (glyphs - cached >= 1.0) NNH_LOG_INFO(demo, "text bench: gain PASS (1 ms or more)");
        else NNH_LOG_ERROR(demo, "text bench: FAIL (gain %.4f ms, under 1 ms)", glyphs - cached);
    }
    return false;
}

void hud_close(HudBench& b) {
    b.cache = nnh::TextCache{};
    b.open = false;
}
