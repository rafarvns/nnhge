#pragma once
// The curve's block (spec 042, D72): a header, then the control points, the knot intervals and the arc-length table,
// all 4-byte aligned, in one allocation or the game's storage. Internal to src/curve/ (-ffp-contract=off).

#include <cstddef>
#include <cstdint>

#include "nnh/curve.hpp"

namespace nnh::detail {

struct CurveBlock {
    int count = 0;    // control points
    int segments = 0; // count − 1 open, count closed
    int samples = 0;  // per segment
    std::uint8_t owned = 0;  // 1: made by create() (freed by the destructor)
    std::uint8_t closed = 0; // 1: a loop
    std::uint16_t reserved = 0;
    Vec3 up{};               // the reference up
    float length = 0;
    // Followed by: Vec3 points[count]; float knots[segments + 2]; float arc[segments * samples + 1].

    Vec3* points() { return reinterpret_cast<Vec3*>(this + 1); }
    const Vec3* points() const { return reinterpret_cast<const Vec3*>(this + 1); }
    /// knots()[j] = √|P(j) − P(j − 1)|, the centripetal knot interval ending at point j, for j = 0..segments + 1
    /// (open curves: mirrored phantom points at −1 and count; closed curves: indices wrap).
    float* knots() { return reinterpret_cast<float*>(points() + count); }
    const float* knots() const { return reinterpret_cast<const float*>(points() + count); }
    /// arc()[k] = the arc length at sample k (k = segment × samples + j), arc()[0] = 0.
    float* arc() { return knots() + segments + 2; }
    const float* arc() const { return knots() + segments + 2; }
    int sample_count() const { return segments * samples + 1; }
};
static_assert(sizeof(CurveBlock) == 32 && alignof(CurveBlock) == 4);

inline int curve_segments(int count, bool closed) { return closed ? count : count - 1; }

inline std::size_t curve_block_bytes(int count, bool closed, int samples) {
    const auto segments = static_cast<std::size_t>(curve_segments(count, closed));
    return sizeof(CurveBlock) + sizeof(Vec3) * static_cast<std::size_t>(count) + sizeof(float) * (segments + 2) +
           sizeof(float) * (segments * static_cast<std::size_t>(samples) + 1);
}

/// Control point i with the phantom ends (open) or wrapped (closed), for i in −1..count.
Vec3 curve_point(const CurveBlock& b, int i);

/// One segment's points (relative to P1) and knots (relative to t1), read once and reused by every evaluation in the
/// segment: the same values, so the same bits, without four point lookups (and a closed curve's integer divisions,
/// done in software on the 3DS) per evaluation.
struct CurveSegment {
    Vec3 origin, p0, p2, p3; // p1 = 0
    float t0, t2, t3;        // t1 = 0
};
CurveSegment curve_segment(const CurveBlock& b, int s);
/// Position, d(position)/du and |d(position)/du| of a segment at local parameter u (0..1), by the pyramid.
Vec3 curve_eval(const CurveSegment& l, float u);
Vec3 curve_derivative(const CurveSegment& l, float u);
float curve_speed(const CurveSegment& l, float u);
/// Simpson's rule for the arc length from u = a to b given the speeds at both ends (the one expression every caller
/// shares, so a table entry and a Newton step agree bit for bit).
float curve_simpson(const CurveSegment& l, float a, float b_u, float speed_a, float speed_b);

/// The same, by segment index (the segment read each call).
Vec3 curve_eval(const CurveBlock& b, int s, float u);
Vec3 curve_derivative(const CurveBlock& b, int s, float u);
float curve_speed(const CurveBlock& b, int s, float u);
/// The arc length of segment `s` from u = a to b (Simpson's rule).
float curve_arc_between(const CurveBlock& b, int s, float a, float b_u);
/// The local parameter of sample j of a segment.
inline float curve_sample_u(const CurveBlock& b, int j) { return static_cast<float>(j) / static_cast<float>(b.samples); }

/// A distance mapped into the curve: open clamps to 0..length, closed wraps; non-finite → 0.
float curve_fold(const CurveBlock& b, float distance);
/// Where a folded distance lies: its segment, local parameter and table sample. `hint` (a sample index, or −1) starts
/// a walk instead of the binary search; both find the same sample.
struct CurvePlace {
    int segment = 0;
    float u = 0;
    int sample = 0;
};
CurvePlace curve_locate(const CurveBlock& b, float folded, int hint);
/// The arc length at (segment, u).
float curve_distance_at(const CurveBlock& b, int segment, float u);
/// The frame at a place.
CurveFrame curve_frame(const CurveBlock& b, const CurvePlace& at);
/// A unit vector, or `fallback` when `v` is zero or not finite (no assert).
Vec3 curve_unit(Vec3 v, Vec3 fallback);

} // namespace nnh::detail
