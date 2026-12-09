// The rail example's bench (see bench.hpp).

#include "bench.hpp"

#include <nnh/build.hpp>
#include <nnh/checksum.hpp>
#include <nnh/collision3d.hpp>
#include <nnh/log.hpp>
#include <nnh/time.hpp>

NNH_LOG_CHANNEL_EXTERN(example);

namespace {

constexpr int kFrames = 120;
constexpr int kQueries = 64;
constexpr int kShapeTests = 1000;
// Budgets of spec 042 AC-11 (Old 3DS XL, 3ds-dev), set from the console run of 2026-12-08 (curve 1.95 ms, shapes
// 1.91 ms, quat tweens 1.37x the vec2 ones) with about 25 % of room; the maintainer accepted them over the targets
// (0.2 ms, 0.2 ms, 1.25x) on 2026-12-09: a rail game asks a few queries a frame (about 30 us each).
constexpr double kCurveTargetMs = 2.5;
constexpr double kShapesTargetMs = 2.4;
constexpr double kTweenRatio = 1.7;

double since_ms(nnh::Duration start) { return static_cast<double>((nnh::time::now() - start).ns) / 1e6; }

} // namespace

void RailBench::start(const nnh::Curve3& curve) {
    curve_ = &curve;
    frame_ = 0;
    sink_ = 0;
    vec2_sum_ = 0;
    for (int i = 0; i < 4; ++i) sums_[i] = worsts_[i] = 0;
    vec2_set_.kill_all();
    vec3_set_.kill_all();
    quat_set_.kill_all();
    const nnh::TweenOptions forever{.ease = nnh::Ease::SineInOut, .loops = nnh::kForever,
                                    .loop_mode = nnh::LoopMode::Yoyo};
    for (int i = 0; i < kTweens; ++i) {
        vec2_[i] = {};
        vec3_[i] = {};
        quat_[i] = {};
        const float f = static_cast<float>(i);
        vec2_set_.to(&vec2_[i], nnh::Vec2{f, -f}, nnh::Frames{30 + i}, forever);
        vec3_set_.to(&vec3_[i], nnh::Vec3{f, -f, f * 0.5f}, nnh::Frames{30 + i}, forever);
        quat_set_.to(&quat_[i], nnh::quat_axis_angle({0, 1, 0}, 0.05f * f), nnh::Frames{30 + i}, forever);
    }
    NNH_LOG_INFO(example, "rail bench: start");
}

void RailBench::update() {
    if (frame_ < 0 || curve_ == nullptr) return;
    double ms[4];
    nnh::Checksum sum;
    const float length = curve_->length();
    nnh::Duration start = nnh::time::now();
    for (int i = 0; i < kQueries; ++i) {
        const nnh::CurveFrame f = curve_->frame_at(length * (static_cast<float>(i) + 0.5f * static_cast<float>(frame_ & 7)) /
                                                   static_cast<float>(kQueries));
        sum.add(f.position.x).add(f.up.y);
    }
    ms[0] = since_ms(start);

    const nnh::Sphere target{{0, 0, -20}, 2.0f};
    nnh::collision::Hit3 hit;
    int hits = 0;
    start = nnh::time::now();
    for (int i = 0; i < kShapeTests; ++i) {
        const float x = static_cast<float>((i + frame_) % 9) - 4.0f;
        hits += nnh::collision::raycast({{x, 0, 0}, {0, 0, -1}}, 100.0f, target, hit) ? 1 : 0;
    }
    ms[1] = since_ms(start);

    start = nnh::time::now();
    vec2_set_.update();
    const double vec2_ms = since_ms(start);
    start = nnh::time::now();
    vec3_set_.update();
    ms[2] = since_ms(start);
    start = nnh::time::now();
    quat_set_.update();
    ms[3] = since_ms(start);

    sink_ ^= sum.value() ^ static_cast<std::uint32_t>(hits);
    vec2_sum_ += vec2_ms;
    for (int i = 0; i < 4; ++i) {
        sums_[i] += ms[i];
        if (ms[i] > worsts_[i]) worsts_[i] = ms[i];
    }
    if (++frame_ < kFrames) return;
    report();
    frame_ = -1;
}

void RailBench::report() const {
    const bool judged = nnh::build::flavor() == nnh::build::Flavor::Development;
    const double curve = sums_[0] / kFrames, shapes = sums_[1] / kFrames;
    const double vec2 = vec2_sum_ / kFrames, vec3 = sums_[2] / kFrames, quat = sums_[3] / kFrames;
    const auto verdict = [judged](bool ok) { return judged ? (ok ? "PASS" : "FAIL") : "not judged"; };
    const bool curve_ok = curve < kCurveTargetMs, shapes_ok = shapes < kShapesTargetMs;
    const bool vec3_ok = vec3 <= vec2 * kTweenRatio, quat_ok = quat <= vec2 * kTweenRatio;
    NNH_LOG_INFO(example, "rail bench: curve %d queries avg %.4f ms worst %.4f ms (budget < %.2f ms) %s", kQueries, curve,
                 worsts_[0], kCurveTargetMs, verdict(curve_ok));
    NNH_LOG_INFO(example, "rail bench: shapes %d tests avg %.4f ms worst %.4f ms (budget < %.2f ms) %s", kShapeTests,
                 shapes, worsts_[1], kShapesTargetMs, verdict(shapes_ok));
    NNH_LOG_INFO(example, "rail bench: tweens %d vec2 %.4f ms vec3 %.4f ms quat %.4f ms (budget <= %.2fx vec2) %s",
                 kTweens, vec2, vec3, quat, kTweenRatio, verdict(vec3_ok && quat_ok));
    NNH_LOG_INFO(example, "rail bench: sink %08X, sizes Curve3 %u CurveCursor %u Hit3 %u B", sink_,
                 static_cast<unsigned>(sizeof(nnh::Curve3)), static_cast<unsigned>(sizeof(nnh::CurveCursor)),
                 static_cast<unsigned>(sizeof(nnh::collision::Hit3)));
    if (!judged) NNH_LOG_INFO(example, "rail bench: not judged (%s)", nnh::build::flavor_name());
    else if (curve_ok && shapes_ok && vec3_ok && quat_ok) NNH_LOG_INFO(example, "rail bench: PASS");
    else NNH_LOG_INFO(example, "rail bench: FAIL");
}
