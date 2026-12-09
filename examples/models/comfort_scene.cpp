// The comfort page's flow (comfort_scene.hpp): entering and leaving (the HUD layer's depth, the zones), the readout
// log, the check. -ffp-contract=off (CMakeLists.txt): the camera's numbers are the console's.

#include "comfort_scene.hpp"

#include <cstdio>
#include <cstdlib>
#include <nnh/build.hpp>
#include <nnh/input.hpp>
#include <nnh/stereo.hpp>
#include <nnh/system.hpp>

#include "comfort_self_check.hpp"

namespace {

constexpr int kHudLayer = 12;
constexpr nnh::Rect kHudZone{4, 4, 150, 30};      ///< the HUD panel (comfort_draw.cpp draws it there)
constexpr nnh::Rect kCheckZone{150, 70, 100, 100}; ///< the check pose's crate

} // namespace

nnh::Camera3D ComfortScene::camera() {
    nnh::Camera3D cam; // at (0, 0, 5) looking down −z: the ship at the origin is 5 ahead
    cam.far_plane = 60;
    nnh::gfx3d::set_stereo_intent(cam, 5, 9); // the ship at the screen, infinity at most 9 px behind
    cam.stereo.max_pop_out = 8;               // nothing more than 8 px in front, at every slider position
    return cam;
}

void ComfortScene::on_enter() {
    NNH_LOG_INFO(example, "comfort: page");
    nnh::gfx3d::set_world_layer(nnh::Screen::Top, 8);
    nnh::stereo::set_layer_parallax(nnh::Screen::Top, kHudLayer, -3.0f); // the HUD just in front of the screen
    nnh::gfx3d::set_hud_zones(nnh::Screen::Top, &kHudZone, 1, 1.0f);
    mode_ = Mode::Show;
    t_ = 0;
    std::snprintf(status_, sizeof status_, "limit 8 px, HUD at -3 px");
}

void ComfortScene::on_exit() {
    nnh::stereo::reset_layers(nnh::Screen::Top);
    nnh::gfx3d::set_hud_zones(nnh::Screen::Top, nullptr, 0);
}

void ComfortScene::log_readout() {
    const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
    if (!r.stereo) return;
    NNH_LOG_INFO(example, "comfort: nearest %+.1f#%d farthest %+.1f#%d hud %+.1f over %d/%d",
                 static_cast<double>(r.nearest), r.nearest_draw, static_cast<double>(r.farthest), r.farthest_draw,
                 static_cast<double>(r.under_zone ? r.zone_nearest : 0.0f), r.frames_over, r.frames);
}

void ComfortScene::update_check() {
    if (step_ == 0) {
        const std::uint32_t sum = models::comfort_sum();
        const bool pass = sum == models::kComfortGolden;
        NNH_LOG_INFO(example, "comfort: %s %08X", pass ? "PASS" : "FAIL", static_cast<unsigned>(sum));
        std::snprintf(status_, sizeof status_, "self-check %s %08X", pass ? "PASS" : "FAIL",
                      static_cast<unsigned>(sum));
        nnh::gfx3d::set_hud_zones(nnh::Screen::Top, &kCheckZone, 1, 1.0f); // the counts start at 0
        step_ = 1; // draw() draws the check pose this frame; its readout is read next frame
        return;
    }
    const nnh::StereoReadout r = nnh::gfx3d::stereo_readout();
    if (!nnh::build::kDevToolsEnabled) {
        NNH_LOG_INFO(example, "comfort: readout off (Release reads zeros: %d draws)", r.nearest_draw);
    } else if (!r.stereo) {
        NNH_LOG_INFO(example, "comfort: readout mono");
    } else {
        NNH_LOG_INFO(example, "comfort: readout slider %.2f nearest %+.2f#%d hud %+.2f over %d/%d",
                     static_cast<double>(nnh::system::stereo_slider()), static_cast<double>(r.nearest), r.nearest_draw,
                     static_cast<double>(r.zone_nearest), r.frames_over, r.frames);
    }
    nnh::gfx3d::set_hud_zones(nnh::Screen::Top, &kHudZone, 1, 1.0f);
    mode_ = Mode::Show;
}

void ComfortScene::update() {
    if (nnh::input::pressed(nnh::Button::Start)) return nnh::scenes::pop();
    if (nnh::input::pressed(nnh::Button::B) && demos_.showcase != nullptr)
        return nnh::scenes::replace(*demos_.showcase);
    if (mode_ == Mode::Check) return update_check();
    if (mode_ == Mode::Bench) return bench_update();
    if (t_ < 0) NNH_LOG_INFO(example, "comfort bench: done (costs: docs/api/gfx3d.md, from the console)");
    ++t_;
    if (t_ % 60 == 0) log_readout();
    if (nnh::input::pressed(nnh::Button::X)) {
        mode_ = Mode::Check;
        step_ = 0;
        NNH_LOG_INFO(example, "comfort: check started");
    }
    if (nnh::input::pressed(nnh::Button::Y)) {
        mode_ = Mode::Bench;
        case_ = frame_ = 0;
        sum_ns_ = worst_ns_ = sub_ns_ = readout_ns_ = 0;
        missed_ = submissions_ = 0;
        const char* frames = std::getenv("MODELS_BENCH_FRAMES");
        frames_per_case_ = frames != nullptr && std::atoi(frames) > 0 ? std::atoi(frames) : 600;
        NNH_LOG_INFO(example, "comfort bench: started (%d frames per case)", frames_per_case_);
    }
}

void ComfortScene::draw() {
    if (mode_ == Mode::Bench) {
        bench_draw();
    } else if (mode_ == Mode::Check && step_ >= 1) {
        draw_check_pose();
    } else {
        draw_world(t_);
    }
    draw_bottom();
}
