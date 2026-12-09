// CurveCursor (spec 042 FR-6, D72): a distance and a speed moved one 60 Hz frame at a time, a speed profile by
// stretches, the end rules, and the table sample of its last advance (a walk instead of a binary search; the same
// sample, so the same bits). Divisions by the constant 60 (exact rule); -ffp-contract=off.

#include <type_traits>

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"
#include "nnh/assert.hpp"

namespace nnh {

static_assert(sizeof(CurveCursor) <= 32, "CurveCursor is a small value (plan 042)");
static_assert(std::is_trivially_copyable_v<CurveCursor>);

namespace {

constexpr float kFrameRate = 60.0f;

bool profile_ok(SpeedProfile p) {
    if (p.count == 0) return true;
    if (p.stretches == nullptr || p.count < 0 || p.count > 32767) return false;
    for (int i = 0; i < p.count; ++i) {
        const SpeedStretch& s = p.stretches[i];
        if (!detail::finite(s.from) || !detail::finite(s.speed) || !detail::finite(s.accel)) return false;
        if (!(s.accel >= 0.0f)) return false;
        if (i > 0 && !(s.from > p.stretches[i - 1].from)) return false;
    }
    return true;
}

} // namespace

void CurveCursor::set_profile(SpeedProfile profile) {
    if (!profile_ok(profile)) {
        NNH_ASSERT(false, "CurveCursor::set_profile(): stretches out of order, not finite or with a negative accel");
        return;
    }
    stretches_ = profile.count > 0 ? profile.stretches : nullptr;
    count_ = static_cast<std::int16_t>(profile.count > 0 ? profile.count : 0);
    stretch_ = -1;
}

void CurveCursor::set_distance(float distance) {
    distance_ = detail::finite(distance) ? distance : 0.0f;
    flags_ = static_cast<std::uint8_t>(flags_ & ~(kAtEnd | kReached));
    hint_ = -1;
}

void CurveCursor::set_speed(float speed) {
    if (!detail::finite(speed)) speed = 0.0f;
    speed_ = speed;
    base_speed_ = speed;
}

void CurveCursor::advance(const Curve3& curve) {
    flags_ = static_cast<std::uint8_t>(flags_ & ~kReached);
    if (!curve.valid()) return;
    const float length = curve.length();

    // The target: the last stretch starting at or before the distance (a fixed-order scan of a handful), else our own.
    float target = base_speed_;
    float accel = 0.0f;
    int active = -1;
    for (int i = 0; i < count_; ++i) {
        if (stretches_[i].from > distance_) break;
        active = i;
    }
    if (active >= 0) {
        target = stretches_[active].speed;
        accel = stretches_[active].accel;
    }
    stretch_ = static_cast<std::int16_t>(active);
    if (accel > 0.0f) {
        const float step = accel / kFrameRate;
        const float change = target - speed_;
        speed_ = change > step ? speed_ + step : (change < -step ? speed_ - step : target);
    } else {
        speed_ = target;
    }

    const float move = speed_ / kFrameRate;
    const bool backward = (flags_ & kBackward) != 0;
    float d = backward ? distance_ - move : distance_ + move;
    const bool was_at_end = (flags_ & kAtEnd) != 0;
    bool hit = false;
    if (d >= length || d <= 0.0f) {
        const bool past_far = d >= length;
        switch (end_) {
        case CurveEnd::Stop:
            d = past_far ? length : 0.0f;
            hit = !was_at_end && move != 0.0f;
            flags_ = static_cast<std::uint8_t>(flags_ | kAtEnd);
            break;
        case CurveEnd::Loop:
            if (d > length || d < 0.0f || (past_far && move != 0.0f)) {
                d = past_far ? d - length : d + length;
                if (!(d >= 0.0f && d < length)) d = 0.0f; // more than a whole lap in one frame
                hit = true;
            }
            break;
        case CurveEnd::Bounce:
            if (d > length || d < 0.0f || (past_far && move != 0.0f)) {
                d = past_far ? length - (d - length) : -d;
                if (!(d >= 0.0f && d <= length)) d = past_far ? length : 0.0f;
                flags_ = static_cast<std::uint8_t>(flags_ ^ kBackward);
                hit = true;
            }
            break;
        }
    } else {
        flags_ = static_cast<std::uint8_t>(flags_ & ~kAtEnd);
    }
    distance_ = d;
    if (hit) flags_ = static_cast<std::uint8_t>(flags_ | kReached);
    hint_ = detail::curve_locate(*curve.block_, detail::curve_fold(*curve.block_, distance_), hint_).sample;
}

Vec3 CurveCursor::position(const Curve3& curve) const {
    if (!curve.valid()) return {};
    const detail::CurveBlock& b = *curve.block_;
    const detail::CurvePlace p = detail::curve_locate(b, detail::curve_fold(b, distance_), hint_);
    return detail::curve_eval(b, p.segment, p.u);
}

CurveFrame CurveCursor::frame(const Curve3& curve) const {
    if (!curve.valid()) return {};
    const detail::CurveBlock& b = *curve.block_;
    return detail::curve_frame(b, detail::curve_locate(b, detail::curve_fold(b, distance_), hint_));
}

} // namespace nnh
