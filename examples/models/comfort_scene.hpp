#pragma once
// The models comfort page (spec 041 part A, AC-8, AC-9): stereo comfort and 2D at a depth —
//   a ship on the focal plane (set_stereo_intent: depth 5 at the screen, infinity at most 9 px behind), debris flying
//   past the camera under max_pop_out = 8 (faded and cut at the comfort depth), a background sky, a HUD panel on layer
//   12 at −3 px (stereo::set_layer_parallax) declared as a HUD zone, and a 2D reticle on the ship in a ParallaxScope at
//   the ship's depth; the readout (gfx3d::stereo_readout) on the bottom screen and logged every second in stereo:
//   "comfort: nearest <p>#<draw> farthest <p>#<draw> hud <p> over <n>/<m>".
// RIGHT in the showcase opens it (MODELS_SHOT=comfort or MODELS_DEMO=comfort start on it). X: the check — the
// self-check ("comfort: PASS <sum>"), then one frame of the check pose (a crate through the comfort depth under a zone)
// and its readout: "comfort: readout slider <s> nearest <p>#<draw> hud <p> over <n>/<m>" or "comfort: readout mono".
// Y: the bench (comfort_bench.cpp). B: the showcase; START: quit.

#include <cstdint>
#include <nnh/gfx3d.hpp>
#include <nnh/mesh.hpp>
#include <nnh/scene.hpp>

#include "world.hpp"

class ComfortScene : public nnh::Scene {
public:
    ComfortScene(World& world, Demos& demos) : world_(world), demos_(demos) {}
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

    /// The page's camera (the check pose's too): behind the ship, the comfort limit set.
    static nnh::Camera3D camera();

private:
    enum class Mode { Show, Check, Bench };
    // comfort_draw.cpp
    void draw_world(int t) const;
    void draw_debris(int t) const;
    void draw_hud() const;
    void draw_reticle(const nnh::Camera3D& cam) const;
    void draw_check_pose() const;
    void draw_bottom() const;
    // comfort_scene.cpp
    void log_readout();
    void update_check();
    // comfort_bench.cpp
    void bench_update();
    void bench_draw();

    World& world_;
    Demos& demos_;
    Mode mode_ = Mode::Show;
    int t_ = 0;
    int step_ = 0;
    // The bench.
    int case_ = 0;
    int frame_ = 0;
    int frames_per_case_ = 600;
    std::int64_t sum_ns_ = 0, worst_ns_ = 0, sub_ns_ = 0, readout_ns_ = 0;
    int missed_ = 0, submissions_ = 0;
    char status_[96] = {};
};
