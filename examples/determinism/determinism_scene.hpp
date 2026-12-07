#pragma once
// The showcase (spec 037 AC-9). Top screen: a field of hashed stars and a ship smoothed towards the touched point;
// both live in **world time**, a step clock. L held = slow motion (3/10), B = hit-stop (12 frames) with a burst of
// seeded sparks. A tween set is driven by the same clock (the ship's pulse slows with the world). The cursor on the
// bottom screen has a second clock that stays at full speed. Between two world steps everything is drawn blended.
// Every 60 frames: `determinism: frame N sum XXXXXXXX`, a checksum of the whole state.
// A = a new run (the sums count frames from it), Y = self-check, X = bench, R = float probe, UP / DOWN = the raw /
// smooth subnormal walk, START quits.

#include <cstdint>

#include <nnh/live.hpp>
#include <nnh/math.hpp>
#include <nnh/random.hpp>
#include <nnh/scene.hpp>
#include <nnh/step_clock.hpp>
#include <nnh/tween.hpp>

#include "bench.hpp"
#include "fp_probe.hpp"
#include "subnormal_walk.hpp"

class DeterminismScene : public nnh::Scene {
public:
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    struct Spark {
        nnh::Stepped<nnh::Vec2> position;
        nnh::Vec2 velocity;
        std::int32_t life = 0; ///< world steps left
    };
    static constexpr int kSparks = 8;

    void restart_run();
    void read_controls();
    void step_world();
    void burst();
    std::uint32_t state_sum() const;

    nnh::StepClock world_;        ///< the world: stars, ship, sparks, tweens
    nnh::StepClock cursor_clock_; ///< the cursor: never slowed
    nnh::TweenSet tweens_;
    nnh::Random rng_{2026};
    nnh::Stepped<nnh::Vec2> ship_;
    nnh::Vec2 target_{200, 120}; ///< where the ship goes (top-screen pixels)
    nnh::Vec2 cursor_{160, 120}; ///< bottom-screen pixels
    nnh::Vec2 cursor_target_{160, 120};
    float pulse_ = 0; ///< 0..1, tweened in world time
    Spark sparks_[kSparks];
    std::uint32_t frames_ = 0;
    std::uint32_t world_steps_ = 0;
    std::uint32_t last_sum_ = 0;
    std::int32_t subnormal_frames_ = 0; ///< the watch `fp/subnormals`
    std::int32_t rate_percent_ = 100;   ///< the watch `world/rate`
    bool slow_ = false;
    const char* shot_ = "";
    nnh::live::Handle watches_[3];
    DeterminismBench bench_;
    SubnormalWalk walk_;
    FpProbe probe_;
};
