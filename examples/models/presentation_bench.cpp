// The presentation bench (spec 040 FR-16, AC-10's setup): thirteen cases of 600 frames (MODELS_BENCH_FRAMES shortens
// them), stereo when the slider is up. One line each — "presentation bench: <case> avg <ms> worst <ms> missed
// <n>/<frames> sub <ms> submissions <n> gpu <ms> worst <ms>" (sub = the "gfx submit" scope, Development builds only;
// gpu = the GPU's busy time of a frame from profile::frame_parts(), "gpu -" where the platform can't measure it: the
// simulator, Debug and Release) — then "presentation bench: done".
// The costs go into docs/api/gfx3d.md "Costs" from the Old 3DS XL with the case and the date; no budget is judged
// until that run sets them (AC-10's targets: 64 billboards < 0.5 ms; the background sphere ≤ the same sphere drawn
// normally; 60 Hz on the pages; part B: fog on a full screen adds < 0.3 ms over the same page without fog). Part B's
// cases: the fog page with an opaque backdrop filling the screen, without fog and with it (every pixel fogged: the
// difference is the fog's cost), the page without fog at the screen's saturation 0.5 (every draw through combiner
// stages 3–5), and the fog and grey pages in turn; then, appended so the first ten keep their numbers, the grey page
// alone, the fog page alone (as shown, no backdrop) and the two pages swapped every 30 frames (where a miss comes
// from: one page over the frame, or the swap).

#include <cstdio>
#include <cstring>
#include <nnh/gfx.hpp>
#include <nnh/profile.hpp>
#include <nnh/time.hpp>

#include "presentation_scene.hpp"

namespace {

using nnh::Screen;

constexpr int kCases = 13;
constexpr const char* kCaseNames[kCases] = {"billboards 64 one texture", "quads 64 separate",
                                            "additive full screen",      "background sphere",
                                            "sphere normal",             "pages",
                                            "fog page without fog",      "fog full screen",
                                            "saturation every draw",     "fog and grey pages",
                                            "grey page",                 "fog page",
                                            "fog and grey pages every 30 frames"};
constexpr std::int64_t kMissedNs = 17'500'000; // a frame took longer than one vsync

double ms(std::int64_t ns) { return static_cast<double>(ns) / 1e6; }

std::int64_t scope_ns(const char* name) {
    nnh::profile::ScopeStats scopes[nnh::profile::kMaxScopes];
    const int n = nnh::profile::slowest(scopes, nnh::profile::kMaxScopes);
    for (int i = 0; i < n; ++i)
        if (std::strcmp(scopes[i].name, name) == 0) return scopes[i].total.ns;
    return 0;
}

nnh::Vec3 grid(int i) { return {static_cast<float>(i % 8) * 0.5f - 1.75f, static_cast<float>(i / 8) * 0.3f - 1.05f, 0}; }

} // namespace

void PresentationScene::bench_update() {
    if (case_ >= kCases) return;
    if (frame_ > 1) { // the first two frames of a case settle
        const std::int64_t d = nnh::time::delta().ns;
        sum_ns_ += d;
        worst_ns_ = d > worst_ns_ ? d : worst_ns_;
        missed_ += d > kMissedNs ? 1 : 0;
        sub_ns_ += scope_ns("gfx submit");
        submissions_ = nnh::gfx3d::stats().submissions;
        const nnh::profile::FrameParts parts = nnh::profile::frame_parts();
        if (parts.gpu_measured) {
            gpu_ns_ += parts.gpu.ns;
            gpu_worst_ns_ = parts.gpu.ns > gpu_worst_ns_ ? parts.gpu.ns : gpu_worst_ns_;
            ++gpu_frames_;
        }
    }
    if (++frame_ < frames_per_case_) return;
    const std::int64_t timed = frames_per_case_ > 2 ? frames_per_case_ - 2 : 1;
    char gpu[48] = "gpu -";
    if (gpu_frames_ > 0)
        std::snprintf(gpu, sizeof gpu, "gpu %.2f worst %.2f", ms(gpu_ns_ / gpu_frames_), ms(gpu_worst_ns_));
    NNH_LOG_INFO(example, "presentation bench: %s avg %.2f worst %.2f missed %d/%d sub %.3f submissions %d %s",
                 kCaseNames[case_], ms(sum_ns_ / timed), ms(worst_ns_), missed_, frames_per_case_, ms(sub_ns_ / timed),
                 submissions_, gpu);
    sum_ns_ = worst_ns_ = sub_ns_ = gpu_ns_ = gpu_worst_ns_ = 0;
    missed_ = frame_ = gpu_frames_ = 0;
    if (++case_ == kCases) {
        std::snprintf(status_, sizeof status_, "bench done");
        mode_ = Mode::Show; // the line below comes next frame: one line per frame
        t_ = -1;
    }
}

void PresentationScene::bench_draw() {
    nnh::gfx3d::set_fog(Screen::Top, {}); // part A's cases: no fog, full saturation, the usual clear colour
    nnh::gfx3d::set_saturation(Screen::Top, 1);
    nnh::gfx::set_clear_color(Screen::Top, nnh::rgb(20, 24, 40));
    nnh::Camera3D cam;
    cam.position = {0, 0, 4};
    nnh::gfx3d::set_camera(Screen::Top, cam);
    nnh::gfx3d::set_lighting(Screen::Top, nnh::Lighting{});
    const nnh::TextureId checker = nnh::texture_id(world_.checker);
    switch (case_) {
    case 0:
        for (int i = 0; i < 64; ++i)
            nnh::gfx3d::draw_billboard(Screen::Top, {.position = grid(i), .size = {0.25f, 0.25f}, .texture = checker});
        break;
    case 1:
        for (int i = 0; i < 64; ++i)
            nnh::gfx3d::draw(Screen::Top, quad_,
                             nnh::Transform3D{.position = grid(i), .rotation = nnh::gfx3d::facing_rotation(cam, grid(i))});
        break;
    case 2: {
        static const nnh::Material3D glow{.base_color = {255, 120, 40, 140}, .alpha = nnh::AlphaMode::Add, .lit = false};
        nnh::gfx3d::draw(Screen::Top, world_.ship, nnh::Transform3D{});
        nnh::gfx3d::draw(Screen::Top, quad_, nnh::Transform3D{.position = {0, 0, 1}, .scale = {40, 24, 1}},
                         {.material = &glow});
        break;
    }
    case 3:
    case 4: {
        static nnh::Material3D sky{.base_color = {30, 60, 170, 255}, .lit = false, .cull_back = false};
        const bool background = case_ == 3;
        nnh::gfx3d::draw(Screen::Top, world_.sphere,
                         nnh::Transform3D{.position = background ? nnh::Vec3{} : cam.position,
                                          .scale = background ? nnh::Vec3{1, 1, 1} : nnh::Vec3{80, 80, 80}},
                         {.material = &sky, .group = background ? nnh::DrawGroup3D::Background : nnh::DrawGroup3D::World});
        break;
    }
    case 5: pages_.draw(frame_ % PresentationPages::kPartAPages, frame_); break; // part A's five, as measured
    case 6:
    case 7: pages_.fog(frame_, case_ == 7, 1, true); break; // a backdrop: every pixel fogged in case 7
    case 8: pages_.fog(frame_, false, 0.5f); break;
    case 9: pages_.draw(PresentationPages::kPartAPages + frame_ % 2, frame_); break;
    case 10: pages_.draw(PresentationPages::kPartAPages + 1, frame_); break; // grey
    case 11: pages_.draw(PresentationPages::kPartAPages, frame_); break;     // fog
    case 12: pages_.draw(PresentationPages::kPartAPages + frame_ / 30 % 2, frame_); break;
    default: break;
    }
    char line[64];
    std::snprintf(line, sizeof line, "bench: %s %d/%d", case_ < kCases ? kCaseNames[case_] : "done", frame_,
                  frames_per_case_);
    nnh::gfx::draw_text(Screen::Top, {4, 4}, line, {.layer = 9});
}
