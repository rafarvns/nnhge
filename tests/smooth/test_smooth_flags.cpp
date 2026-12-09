// The smoothing helpers and the CPU's flags (spec 037 FR-6, AC-3; T6.4): over 100,000 inputs of the documented range
// no helper computes or reads a subnormal (the sticky flags stay clear), and every sequence is bit for bit the same
// whether subnormals are flushed (the console, the simulator) or kept (a plain PC). Uses the contract's flags
// directly, so it means the same in Release.

#include "nnh/logic3d.hpp"
#include "nnh/platform/float_env.hpp"
#include "nnh/random.hpp"
#include "nnh/smooth.hpp"
#include "test.hpp"

#include <cstring>
#include <initializer_list>

namespace platform = nnh::platform;
using nnh::Random;
using nnh::Vec2;
using nnh::Vec3;

namespace {

std::uint32_t bits(float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

/// 0, or ±2^e with a random mantissa, e in [-32, 32): the documented range of values and targets.
float in_range(Random& r) {
    if (r.below(16) == 0) return 0.0f;
    float v = 1.0f + r.unit();
    const int e = r.range(-32, 31);
    for (int i = 0; i < (e < 0 ? -e : e); ++i) v = e < 0 ? v * 0.5f : v * 2.0f;
    return v * r.sign();
}
/// A factor in [2^-16, 1].
float factor(Random& r) {
    float f = 1.0f;
    for (std::uint32_t i = r.below(17); i > 0; --i) f *= 0.5f;
    return f;
}
/// A snap or a step in [2^-32, 2^8).
float small_positive(Random& r) {
    float v = 1.0f + r.unit();
    const int e = r.range(-32, 7);
    for (int i = 0; i < (e < 0 ? -e : e); ++i) v = e < 0 ? v * 0.5f : v * 2.0f;
    return v;
}

/// One fixed mix of every helper; folds each result's bits.
std::uint32_t run_sequences(int rounds) {
    Random r{20261207};
    std::uint32_t sum = 0x811C9DC5u;
    const auto fold = [&sum](float f) { sum = (sum ^ bits(f)) * 16777619u; };
    for (int i = 0; i < rounds; ++i) {
        float x = in_range(r);
        const float target = in_range(r);
        const float f = factor(r);
        for (int step = 0; step < 40; ++step) fold(x = nnh::smooth(x, target, f));
        Vec2 p{in_range(r), in_range(r)};
        const Vec2 goal{in_range(r), in_range(r)};
        const float max_step = small_positive(r);
        for (int step = 0; step < 10; ++step) {
            p = nnh::smooth(p, goal, f, small_positive(r));
            p = nnh::approach(p, goal, max_step);
            fold(p.x);
            fold(p.y);
        }
        Vec3 q{in_range(r), in_range(r), in_range(r)};
        const Vec3 q_goal{in_range(r), in_range(r), in_range(r)};
        for (int step = 0; step < 10; ++step) {
            q = nnh::approach(nnh::smooth(q, q_goal, f), q_goal, max_step);
            fold(q.x);
            fold(q.y);
            fold(q.z);
        }
        float a = r.range(-100.0f, 100.0f);
        const float a_goal = r.range(-100.0f, 100.0f);
        for (int step = 0; step < 10; ++step) {
            fold(a = nnh::smooth_angle(a, a_goal, f));
            fold(a = nnh::approach_angle(a, a_goal, max_step));
            fold(nnh::angle_difference(a, a_goal));
        }
        fold(x = nnh::approach(x, target, max_step));
    }
    return sum;
}

} // namespace

NNH_TEST(smooth_never_underflows_in_range) {
    if (!platform::float_flush_supported()) return; // no flags on this host
    for (const bool flush : {true, false}) { // kept: a subnormal operand would be flagged too
        const std::uint32_t before = platform::float_flush_set(flush);
        (void)platform::float_flags_take();
        (void)run_sequences(2500); // 2,500 rounds x 40+ calls: over 100,000 inputs
        CHECK(platform::float_flags_take() == 0);
        platform::float_flush_restore(before);
    }
    // The check bites: the raw smoother of FB-020 does set the flags.
    const std::uint32_t before = platform::float_flush_set(true);
    volatile float raw = 0.65f;
    for (int frame = 0; frame < 1000; ++frame) raw = raw + (0.0f - raw) * 0.2f;
    CHECK(platform::float_flags_take() != 0);
    platform::float_flush_restore(before);
}

NNH_TEST(smooth_same_bits_flushed_and_kept) {
    if (!platform::float_flush_supported()) return;
    const std::uint32_t before = platform::float_flush_set(true);
    const std::uint32_t flushed = run_sequences(500);
    platform::float_flush_set(false);
    const std::uint32_t kept = run_sequences(500);
    platform::float_flush_restore(before);
    CHECK(flushed == kept);
    CHECK(flushed == 0xE6E513E9u); // the golden: the same on every compiler and, with the example's sum, on the 3DS
}
