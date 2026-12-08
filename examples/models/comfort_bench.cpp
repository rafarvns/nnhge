// The comfort bench (spec 041 AC-9's setup): three cases of 600 frames (MODELS_BENCH_FRAMES shortens them), stereo when
// the slider is up. One line each — "comfort bench: <case> avg <ms> worst <ms> missed <n>/<frames> sub <ms> readout
// <ms> submissions <n>" (sub = the "gfx submit" scope, readout = "stereo readout"; Development builds only) — then
// "comfort bench: done". The costs go into docs/api/gfx3d.md "Costs" from the Old 3DS XL with the case and the date; no
// budget is judged until that run sets them (AC-9's targets: 2D at a depth adds no submission and no measurable frame
// time; the readout < 0.05 ms for 64 draws).

#include <cstdio>
#include <cstring>
#include <nnh/gfx.hpp>
#include <nnh/profile.hpp>
#include <nnh/stereo.hpp>
#include <nnh/time.hpp>

#include "comfort_scene.hpp"

namespace {

using nnh::Screen;

constexpr int kCases = 3;
constexpr const char* kCaseNames[kCases] = {"2d flat 256", "2d at depth 256", "readout 64 draws"};
constexpr std::int64_t kMissedNs = 17'500'000; // a frame took longer than one vsync
constexpr nnh::Rect kZone{4, 4, 150, 30};

double ms(std::int64_t ns) { return static_cast<double>(ns) / 1e6; }

std::int64_t scope_ns(const char* name) {
    nnh::profile::ScopeStats scopes[nnh::profile::kMaxScopes];
    const int n = nnh::profile::slowest(scopes, nnh::profile::kMaxScopes);
    for (int i = 0; i < n; ++i)
        if (std::strcmp(scopes[i].name, name) == 0) return scopes[i].total.ns;
    return 0;
}

/// Case 0 has no 2D depth at all (the frame as without spec 041); case 1 puts two layers at a depth.
void set_layers(int c) {
    nnh::stereo::reset_layers(Screen::Top);
    if (c == 1) {
        nnh::stereo::set_layer_parallax(Screen::Top, 10, -4.0f);
        nnh::stereo::set_layer_parallax(Screen::Top, 12, -3.0f);
    }
}

} // namespace

void ComfortScene::bench_update() {
    if (case_ >= kCases) return;
    if (frame_ == 0) set_layers(case_);
    if (frame_ > 1) { // the first two frames of a case settle
        const std::int64_t d = nnh::time::delta().ns;
        sum_ns_ += d;
        worst_ns_ = d > worst_ns_ ? d : worst_ns_;
        missed_ += d > kMissedNs ? 1 : 0;
        sub_ns_ += scope_ns("gfx submit");
        readout_ns_ += scope_ns("stereo readout");
        submissions_ = nnh::gfx3d::stats().submissions;
    }
    if (++frame_ < frames_per_case_) return;
    const std::int64_t timed = frames_per_case_ > 2 ? frames_per_case_ - 2 : 1;
    NNH_LOG_INFO(example, "comfort bench: %s avg %.2f worst %.2f missed %d/%d sub %.3f readout %.4f submissions %d",
                 kCaseNames[case_], ms(sum_ns_ / timed), ms(worst_ns_), missed_, frames_per_case_, ms(sub_ns_ / timed),
                 ms(readout_ns_ / timed), submissions_);
    sum_ns_ = worst_ns_ = sub_ns_ = readout_ns_ = 0;
    missed_ = frame_ = 0;
    if (++case_ == kCases) {
        std::snprintf(status_, sizeof status_, "bench done");
        nnh::stereo::reset_layers(Screen::Top);
        nnh::stereo::set_layer_parallax(Screen::Top, 12, -3.0f); // the page's HUD again
        mode_ = Mode::Show; // the line below comes next frame: one line per frame
        t_ = -1;
    }
}

void ComfortScene::bench_draw() {
    nnh::gfx3d::set_camera(Screen::Top, camera());
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    const int cubes = case_ == 2 ? 64 : 16;
    for (int i = 0; i < cubes; ++i) {
        const nnh::Vec3 p{static_cast<float>(i % 8) * 0.7f - 2.45f, static_cast<float>(i / 8 % 8) * 0.4f - 1.4f,
                          -static_cast<float>(i % 5)};
        nnh::gfx3d::draw(Screen::Top, world_.cube, nnh::Transform3D{.position = p, .scale = {0.3f, 0.3f, 0.3f}});
    }
    if (case_ < 2) {
        for (int i = 0; i < 256; ++i) {
            const nnh::Vec2 at{static_cast<float>(i % 32) * 12.0f + 8, static_cast<float>(i / 32) * 12.0f + 40};
            nnh::gfx::draw(Screen::Top, world_.checker, at, {.region = {0, 0, 8, 8}, .layer = 10});
        }
    } else {
        nnh::gfx3d::set_hud_zones(Screen::Top, &kZone, 1, 1.0f);
    }
    char line[64];
    std::snprintf(line, sizeof line, "bench: %s %d/%d", case_ < kCases ? kCaseNames[case_] : "done", frame_,
                  frames_per_case_);
    nnh::gfx::draw_text(Screen::Top, {4, 4}, line, {.layer = 12});
}
