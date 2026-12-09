#pragma once
/// @file nnh/smooth.hpp
/// Moving a value towards a target so that it **arrives** (spec 037, decision D58): `approach` (at most a step per
/// frame) and `smooth` (a fraction of what is left per frame, then a snap), for `float`, `Vec2` and angles in radians.
/// Pure functions: value in, value out. For inputs in the documented range no result is a subnormal float, so the
/// bits are the same on the PC and the 3DS (which makes subnormals zero). No libm, no allocation. The `Vec3` forms are
/// in <nnh/logic3d.hpp>. See docs/api/smooth.md and docs/guides/determinism.md.
///
/// **Experimental in 1.x.**
///
/// The documented range: values and targets 0 or 2⁻³² ≤ |x| ≤ 2³²; `factor` in [2⁻¹⁶, 1]; `snap` and `max_step`
/// ≥ 2⁻³². Do not build these files with `-ffast-math` or fused multiply-add (`-march=native`).
///
/// @code
/// camera_x = nnh::smooth(camera_x, player_x, 0.2f);         // a fifth of the way per frame; lands on player_x
/// speed = nnh::approach(speed, top_speed, 0.25f);            // +0.25 per frame, never past top_speed
/// heading = nnh::smooth_angle(heading, wanted, 0.15f);       // the short way round
/// @endcode

#include "nnh/math.hpp"

namespace nnh {

/// The default distance below which `smooth` answers the target: 10⁻⁶ (far below a pixel).
inline constexpr float kSmoothSnap = 1e-6f;

namespace detail {

inline constexpr float kSmoothPi = 3.14159274f;    // float(π)
inline constexpr float kSmoothTwoPi = 6.28318548f; // 2 × float(π), exact doubling
constexpr float smooth_abs(float v) { return v < 0 ? -v : v; }

} // namespace detail

/// `value` moved towards `target` by at most `max_step`; exactly `target` once it is within a step. Never passes the
/// target. A step of 0 or less leaves the value where it is.
constexpr float approach(float value, float target, float max_step) {
    if (!(max_step > 0)) return value;
    const float left = target - value;
    if (detail::smooth_abs(left) <= max_step) return target;
    return left > 0 ? value + max_step : value - max_step;
}

/// `value` moved `factor` (0–1] of the remaining distance; exactly `target` once the rest is at most `snap`, or once a
/// step no longer changes the value (large values: the rest is below what a float can add there). From then on it
/// answers `target`. With factor 0.2 a value 0.65 away lands after 60 frames.
constexpr float smooth(float value, float target, float factor, float snap = kSmoothSnap) {
    const float next = value + (target - value) * factor;
    if (detail::smooth_abs(target - next) <= snap || next == value) return target;
    return next;
}

/// Each coordinate smoothed on its own (no square root, no tiny squares): each lands by itself.
constexpr Vec2 smooth(Vec2 value, Vec2 target, float factor, float snap = kSmoothSnap) {
    return {smooth(value.x, target.x, factor, snap), smooth(value.y, target.y, factor, snap)};
}

/// `value` moved along the straight line towards `target` by at most `max_step`; exactly `target` once the distance is
/// within a step. One square root (correctly rounded on every system).
inline Vec2 approach(Vec2 value, Vec2 target, float max_step) {
    if (!(max_step > 0)) return value;
    const float dx = target.x - value.x;
    const float dy = target.y - value.y;
    const float distance = __builtin_sqrtf(dx * dx + dy * dy);
    if (!(distance > max_step)) return target;
    const float scale = max_step / distance;
    return {value.x + dx * scale, value.y + dy * scale};
}

/// The signed angle from `from` to `to` the short way round, in radians, in (−π, π]. Angles of any size up to about
/// 10⁹ turns; beyond that (or not finite) the answer is 0.
constexpr float angle_difference(float from, float to) {
    float d = to - from;
    const float turns = d * (1.0f / detail::kSmoothTwoPi);
    if (!(turns > -1.0e9f && turns < 1.0e9f)) return 0.0f;
    const int whole = static_cast<int>(turns < 0 ? turns - 0.5f : turns + 0.5f);
    d -= static_cast<float>(whole) * detail::kSmoothTwoPi;
    if (d > detail::kSmoothPi) d -= detail::kSmoothTwoPi;
    if (d <= -detail::kSmoothPi) d += detail::kSmoothTwoPi;
    return d;
}

/// `angle` turned towards `target` by at most `max_step` the short way round; the result is in (−π, π] and is
/// `target` (brought into that range) once within a step.
constexpr float approach_angle(float angle, float target, float max_step) {
    if (!(max_step > 0)) return angle;
    const float left = angle_difference(angle, target);
    if (detail::smooth_abs(left) <= max_step) return angle_difference(0.0f, target);
    return angle_difference(0.0f, left > 0 ? angle + max_step : angle - max_step);
}

/// `angle` turned `factor` of the remaining way towards `target`, the short way round, landing like `smooth`. The
/// result is in (−π, π].
constexpr float smooth_angle(float angle, float target, float factor, float snap = kSmoothSnap) {
    const float left = angle_difference(angle, target);
    const float step = left * factor;
    const float next = angle + step;
    if (detail::smooth_abs(left - step) <= snap || next == angle) return angle_difference(0.0f, target);
    return angle_difference(0.0f, next);
}

} // namespace nnh
