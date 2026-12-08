#pragma once
// Shared paths for the curve tests (spec 042): the uneven path of AC-1 (a short segment between two long ones), a
// closed loop, a path with a vertical stretch, and a dense measurement of arc length done in double on the test side.

#include <cmath>
#include <cstring>

#include "nnh/checksum.hpp"
#include "nnh/curve.hpp"

namespace curve_test {

// AC-1: the first game's trap: a 1.4-unit segment between two 100-unit ones, then a bend.
inline constexpr nnh::Vec3 kUneven[] = {{0, 0, 0},   {0, 0, -100},  {1, 0.5f, -101},
                                        {1, 0.5f, -201}, {30, 10, -300}, {80, 10, -320}};
inline constexpr int kUnevenCount = 6;

inline constexpr nnh::Vec3 kLoop[] = {{0, 0, 0}, {40, 0, -10}, {50, 5, -50}, {10, 5, -70}, {-20, 0, -30}};
inline constexpr int kLoopCount = 5;

// A path that climbs straight up (+y) in its middle: the frame's documented case.
inline constexpr nnh::Vec3 kClimb[] = {{0, 0, 0}, {0, 0, -20}, {0, 20, -20}, {0, 40, -20}, {0, 60, -20}, {0, 60, -40}};
inline constexpr int kClimbCount = 6;

inline nnh::Curve3 make(const nnh::Vec3* points, int count, bool closed = false, int samples = 32) {
    nnh::Result<nnh::Curve3> r = nnh::Curve3::create({.points = points, .count = count, .closed = closed,
                                                     .samples_per_segment = samples});
    return r ? std::move(r.value()) : nnh::Curve3{};
}

inline double dist(nnh::Vec3 a, nnh::Vec3 b) {
    const double x = double(a.x) - b.x, y = double(a.y) - b.y, z = double(a.z) - b.z;
    return std::sqrt(x * x + y * y + z * z);
}

/// The arc length between two raw parameters, by `n` chords (double sums of float positions).
inline double arc_by_chords(const nnh::Curve3& c, double t0, double t1, int n) {
    double sum = 0;
    nnh::Vec3 prev = c.position_at_param(float(t0));
    for (int i = 1; i <= n; ++i) {
        const nnh::Vec3 p = c.position_at_param(float(t0 + (t1 - t0) * i / n));
        sum += dist(prev, p);
        prev = p;
    }
    return sum;
}

inline bool same_bits(nnh::Vec3 a, nnh::Vec3 b) { return std::memcmp(&a, &b, sizeof a) == 0; }
inline bool same_bits(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }

inline void feed(nnh::Checksum& sum, nnh::Vec3 v) {
    sum.add(v.x);
    sum.add(v.y);
    sum.add(v.z);
}

} // namespace curve_test
