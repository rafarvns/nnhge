#pragma once
/// @file nnh/step_clock.hpp
/// Game time in whole steps (spec 037, decision D58): a `StepClock` answers, once per frame, how many logic steps to
/// run now, for a rate given as a whole fraction (3/10 = slow motion, 0 = frozen, 2 = double speed), with hit-stop
/// (`hold`). Integers only: for a rate and a frame count the steps are the same on every system, so slow motion
/// replays exactly. `alpha()`, `blend` and `Stepped<T>` draw smoothly between two steps (for drawing only: blended
/// values stay out of checksums). A clock moves only when asked; clocks are independent values. See
/// docs/api/step-clock.md and docs/guides/determinism.md. `time::FixedStep` is the wall-clock tool and does not replay.
///
/// **Experimental in 1.x.**
///
/// @code
/// nnh::StepClock world;                              // rate 1: one step per frame
/// nnh::Stepped<nnh::Vec2> ship;                      // the last two steps of the ship's position
/// void update() {
///     if (slow_pressed) world.set_rate(3, 10);       // from the next frame
///     if (hit) world.hold(6);                        // hit-stop: six frames without a step
///     for (int n = world.advance(); n > 0; --n) {
///         step_world();                              // the game's logic, and tweens.update() to slow them too
///         ship.step(ship_position);
///     }
/// }
/// void draw() { draw_ship(ship.at(world.alpha())); } // between the two steps
/// @endcode

#include <cstdint>

#include "nnh/assert.hpp"
#include "nnh/math.hpp"

namespace nnh {

struct Color;       // <nnh/gfx.hpp>
struct Transform2D; // <nnh/transform.hpp>

/// A clock that turns frames into logic steps at a whole-fraction rate. 16 bytes, trivially copyable (save and
/// restore it by copying). Numerator 0..65535, denominator 1..65535.
class StepClock {
public:
    /// Rate `numerator / denominator` steps per frame; at most `max_steps` steps are answered for one frame (steps
    /// above the cap are dropped: a rate of 100 with the default cap runs 4 per frame). A denominator of 0 asserts
    /// in Debug/Development and counts as 1; values outside the ranges are clamped.
    constexpr explicit StepClock(int numerator = 1, int denominator = 1, int max_steps = 4)
        : numerator_(clamp_numerator(numerator)), denominator_(clamp_denominator(denominator)),
          max_steps_(max_steps < 1 ? 1 : max_steps) {}

    /// Call once per frame: how many logic steps to run now (0, 1, or more when the rate is above 1). Rate 3/10 answers
    /// 1 on frames 4, 7, 10, 14, 17, 20, … (30 in every 100).
    constexpr int advance() {
        if (held_ > 0) {
            --held_;
            return 0;
        }
        accumulator_ += numerator_;
        const std::uint32_t steps = accumulator_ / denominator_;
        accumulator_ -= steps * denominator_;
        return steps > static_cast<std::uint32_t>(max_steps_) ? max_steps_ : static_cast<int>(steps);
    }

    /// A new rate, seen by the next `advance()`. The part of a step already accumulated is kept (rescaled to the new
    /// denominator, rounded down).
    constexpr void set_rate(int numerator, int denominator = 1) {
        const std::uint16_t new_denominator = clamp_denominator(denominator);
        accumulator_ = static_cast<std::uint32_t>(static_cast<std::uint64_t>(accumulator_) * new_denominator /
                                                  denominator_);
        numerator_ = clamp_numerator(numerator);
        denominator_ = new_denominator;
    }

    /// Hit-stop: the next `frames` answers are 0 and the accumulated part stands; then the clock goes on where it
    /// was, so every later step comes `frames` frames later. A hold during a hold keeps the longer one.
    constexpr void hold(int frames) {
        if (frames > held_) held_ = frames;
    }

    /// The part of a step accumulated, in [0, 1): where to draw between the previous and the current step.
    constexpr float alpha() const { return static_cast<float>(accumulator_) / static_cast<float>(denominator_); }

    constexpr int numerator() const { return numerator_; }
    constexpr int denominator() const { return denominator_; }
    constexpr int held() const { return held_; } ///< frames of hold left
    constexpr int max_steps() const { return max_steps_; }

private:
    static constexpr std::uint16_t clamp_numerator(int n) {
        NNH_ASSERT(n >= 0 && n <= 65535, "StepClock: numerator %d outside 0..65535", n);
        return static_cast<std::uint16_t>(n < 0 ? 0 : n > 65535 ? 65535 : n);
    }
    static constexpr std::uint16_t clamp_denominator(int d) {
        NNH_ASSERT(d >= 1 && d <= 65535, "StepClock: denominator %d outside 1..65535", d);
        return static_cast<std::uint16_t>(d < 1 ? 1 : d > 65535 ? 65535 : d);
    }

    std::uint16_t numerator_;
    std::uint16_t denominator_;
    std::uint32_t accumulator_ = 0; ///< < denominator after advance()
    std::int32_t held_ = 0;
    std::int32_t max_steps_;
};

/// The value `alpha` (0–1) of the way from the previous step to the current one. For drawing.
constexpr float blend(float previous, float current, float alpha) { return previous + (current - previous) * alpha; }
constexpr Vec2 blend(Vec2 previous, Vec2 current, float alpha) {
    return {blend(previous.x, current.x, alpha), blend(previous.y, current.y, alpha)};
}
/// Each channel blended and rounded to nearest. The caller includes <nnh/gfx.hpp>.
Color blend(Color previous, Color current, float alpha);
/// Position and scale blended; the rotation turned the short way round. The caller includes <nnh/transform.hpp>.
Transform2D blend(const Transform2D& previous, const Transform2D& current, float alpha);

/// "Previous and current": the last two steps of a value, to draw between them. `T` is any type with a `blend`
/// (the ones above; `Vec3`, `Quat` and `Transform3D` with <nnh/logic3d.hpp>; a game's own type with its own `blend`
/// in its namespace).
template <class T>
struct Stepped {
    T previous{};
    T current{};

    /// Both steps at once: a teleport or a spawn is not blended.
    constexpr void set(const T& value) {
        previous = value;
        current = value;
    }
    /// A new step: the current value becomes the previous one.
    constexpr void step(const T& next) {
        previous = current;
        current = next;
    }
    /// The value to draw `alpha` of the way from the previous step to the current one.
    constexpr T at(float alpha) const { return blend(previous, current, alpha); }
};

} // namespace nnh
