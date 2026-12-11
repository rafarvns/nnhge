#include "presentation_scene.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>
#include <nnh/build.hpp>
#include <nnh/gfx.hpp>
#include <nnh/input.hpp>
#include <nnh/system.hpp>

#include "presentation_self_check.hpp"

namespace {

constexpr int kMaxProbeWait = 10;

bool close(nnh::Color got, nnh::Color want, int tol) {
    return std::abs(got.r - want.r) <= tol && std::abs(got.g - want.g) <= tol && std::abs(got.b - want.b) <= tol;
}

} // namespace

void PresentationScene::on_enter() {
    load_failed_ = !pages_.load(world_);
    if (load_failed_) NNH_LOG_ERROR(example, "presentation: the page's meshes or billboards could not be made");
    if (auto r = nnh::make_quad({.size = {0.25f, 0.25f}}, {.texture = nnh::texture_id(world_.checker),
                                                         .alpha = nnh::AlphaMode::Cutout, .lit = false}))
        quad_ = std::move(r.value()); // the bench's "quads 64 separate" case (made here: load time)
    const int shot = PresentationPages::find(std::getenv("MODELS_SHOT"));
    page_ = shot >= 0 ? shot : 0;
    t_ = 0;
    mode_ = Mode::Show;
    std::snprintf(status_, sizeof status_, "page %s", PresentationPages::name(page_));
    NNH_LOG_INFO(example, "presentation: %s", PresentationPages::name(page_));
}

void PresentationScene::on_exit() {
    quad_.reset();
    pages_.release();
    nnh::gfx3d::set_fog(nnh::Screen::Top, {}); // part B's pages leave no fog, grey or clear colour behind
    nnh::gfx3d::set_saturation(nnh::Screen::Top, 1);
    nnh::gfx::set_clear_color(nnh::Screen::Top, nnh::rgb(20, 24, 40));
}

bool PresentationScene::compare(const PresentationProbe* e, int n, const char* what) {
    nnh::Color got[kMaxPresentationProbes] = {};
    const int answered = nnh::gfx3d::probe_results(got, n);
    if (answered < n && ++waited_ < kMaxProbeWait) return false;
    for (int i = 0; i < n && !failed_; ++i) {
        const nnh::Color want = e[i].relative >= 0 && e[i].relative < answered
                                    ? reference_saturation(got[e[i].relative], e[i].saturation)
                                    : e[i].want; // part B's grey probes: relative to the quad at saturation 1
        if (answered == n && close(got[i], want, e[i].tolerance)) continue;
        failed_ = true;
        if (answered < n) {
            NNH_LOG_INFO(example, "presentation probes: FAIL %s: no answer after %d frames", what, waited_);
            break;
        }
        NNH_LOG_INFO(example, "presentation probes: FAIL %s %d,%d got %d,%d,%d want %d,%d,%d", what, e[i].at.x,
                     e[i].at.y, got[i].r, got[i].g, got[i].b, want.r, want.g, want.b);
    }
    phase_ = waited_ = 0;
    return true;
}

void PresentationScene::update_check() {
    constexpr int kPages = PresentationPages::kPages;
    if (step_ == 0) { // the self-check, then (Debug/Development) the pixels
        const std::uint32_t sum = models::presentation_sum();
        const bool pass = sum == models::kPresentationGolden;
        NNH_LOG_INFO(example, "presentation: %s %08X", pass ? "PASS" : "FAIL", static_cast<unsigned>(sum));
        std::snprintf(status_, sizeof status_, "self-check %s %08X", pass ? "PASS" : "FAIL", static_cast<unsigned>(sum));
        step_ = 1;
        if (!nnh::build::kDevToolsEnabled) {
            NNH_LOG_INFO(example, "presentation probes: skipped (Release reads no pixels back)");
            mode_ = Mode::Show;
        }
        return;
    }
    if (step_ == kPages + 1 && slider_ < 0.0f) { // the frame after the mono verdict: one line per frame
        slider_ = nnh::system::stereo_slider();
        if (slider_ <= 0.0f) {
            NNH_LOG_INFO(example, "presentation probes stereo: skipped (slider at 0)");
            mode_ = Mode::Show;
        }
        return;
    }
    if (phase_ == 0) {
        phase_ = 1; // asked in draw(); the answer comes a few frames later
        return;
    }
    PresentationProbe e[kMaxPresentationProbes];
    const bool stereo = step_ > kPages;
    const int n = stereo ? presentation_stereo_probes(step_ - kPages - 1, slider_, e) : presentation_probes(step_ - 1, e);
    if (!compare(e, n, stereo ? (step_ == kPages + 1 ? "overlay-left" : "overlay-right") : PresentationPages::name(step_ - 1)))
        return;
    if (failed_) {
        mode_ = Mode::Show;
        return;
    }
    if (step_ - 1 >= PresentationPages::kPartAPages && !stereo) // part B's own verdict lines
        NNH_LOG_INFO(example, "presentation probes %s: PASS", PresentationPages::name(step_ - 1));
    ++step_;
    if (step_ == kPages + 1) {
        NNH_LOG_INFO(example, "presentation probes: PASS");
        std::snprintf(status_, sizeof status_, "probes PASS");
        slider_ = -1.0f; // read next frame
    } else if (step_ == kPages + 3) {
        NNH_LOG_INFO(example, "presentation probes stereo: PASS");
        std::snprintf(status_, sizeof status_, "probes PASS (mono and stereo)");
        mode_ = Mode::Show;
    }
}

void PresentationScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    if ((load_failed_ || nnh::input::pressed(nnh::Button::B)) && demos_.showcase != nullptr)
        return nnh::scenes::replace(*demos_.showcase); // without its meshes the page can't draw
    if (mode_ == Mode::Check) return update_check();
    if (mode_ == Mode::Bench) return bench_update();
    if (t_ < 0) NNH_LOG_INFO(example, "presentation bench: done (costs: docs/api/gfx3d.md, from the console)");
    ++t_;
    const int step = nnh::input::pressed(nnh::Button::R) ? 1 : (nnh::input::pressed(nnh::Button::L) ? -1 : 0);
    if (step != 0) {
        page_ = (page_ + step + PresentationPages::kPages) % PresentationPages::kPages;
        t_ = 0;
        NNH_LOG_INFO(example, "presentation: %s", PresentationPages::name(page_));
        std::snprintf(status_, sizeof status_, "page %s", PresentationPages::name(page_));
    }
    if (nnh::input::pressed(nnh::Button::X)) {
        mode_ = Mode::Check;
        step_ = phase_ = waited_ = 0;
        failed_ = false;
        NNH_LOG_INFO(example, "presentation: check started");
    }
    if (nnh::input::pressed(nnh::Button::Y)) {
        mode_ = Mode::Bench;
        case_ = frame_ = 0;
        sum_ns_ = worst_ns_ = sub_ns_ = 0;
        missed_ = submissions_ = 0;
        const char* frames = std::getenv("MODELS_BENCH_FRAMES");
        frames_per_case_ = frames != nullptr && std::atoi(frames) > 0 ? std::atoi(frames) : 600;
        NNH_LOG_INFO(example, "presentation bench: started (%d frames per case)", frames_per_case_);
    }
}

void PresentationScene::draw() {
    constexpr int kPages = PresentationPages::kPages;
    if (mode_ == Mode::Bench) {
        bench_draw();
    } else if (mode_ == Mode::Check && step_ >= 1) {
        const bool stereo = step_ > kPages;
        pages_.draw(stereo ? 2 : step_ - 1, 0); // the probe pose
        if (phase_ == 1 && waited_ == 0) {
            PresentationProbe e[kMaxPresentationProbes];
            nnh::Probe at[kMaxPresentationProbes];
            const int n = stereo ? presentation_stereo_probes(step_ - kPages - 1, slider_, e) : presentation_probes(step_ - 1, e);
            for (int i = 0; i < n; ++i) at[i] = e[i].at;
            nnh::gfx3d::request_probes(nnh::Screen::Top, step_ == kPages + 2 ? nnh::Eye::Right : nnh::Eye::Left, at, n);
        }
    } else {
        pages_.draw(page_, t_);
    }
    const nnh::Stats3D s = nnh::gfx3d::stats();
    char text[256];
    std::snprintf(text, sizeof text,
                  "models presentation\n%s\n%d draws %d submissions\n%d culled\n\nL/R page  X check  Y bench\nB "
                  "showcase  START quit",
                  status_, s.draws, s.submissions, s.culled);
    nnh::gfx::draw_text(nnh::Screen::Bottom, {8, 8}, text, {});
}
