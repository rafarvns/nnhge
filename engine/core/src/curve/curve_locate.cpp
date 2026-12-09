// Distance ↔ (segment, local parameter) (spec 042 FR-2, D72): folding a distance into the curve, the table search (a
// binary search, or a walk from a cursor's hint: the same sample), a linear guess and exactly three Newton steps on
// arc(u_lo, u) = wanted, kept inside the sample; and the queries by raw parameter. -ffp-contract=off.

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh {
namespace detail {
namespace {

constexpr int kNewtonSteps = 3;

// t mapped into 0..period: open clamps, closed wraps (no libm: an integer floor). Non-finite → 0.
float fold_into(float t, float period, bool wrap) {
    if (!finite(t)) return 0.0f;
    if (!wrap) return t < 0.0f ? 0.0f : (t > period ? period : t);
    if (t >= 0.0f && t < period) return t;
    const float q = t / period;
    if (!(q > -8388608.0f && q < 8388608.0f)) return 0.0f; // beyond 2²³ turns: no fraction left
    int n = static_cast<int>(q);
    if (static_cast<float>(n) > q) --n;
    float r = t - static_cast<float>(n) * period;
    if (r < 0.0f) r += period;
    if (r >= period) r -= period;
    return r >= 0.0f && r < period ? r : 0.0f;
}

// The last sample k (0..last − 1) with arc[k] <= d, for 0 < d < arc[last].
int find_sample(const CurveBlock& b, float d, int hint) {
    const float* arc = b.arc();
    const int last = b.sample_count() - 1;
    if (hint >= 0 && hint < last) {
        int k = hint;
        while (k + 1 < last && arc[k + 1] <= d) ++k;
        while (k > 0 && arc[k] > d) --k;
        return k;
    }
    int lo = 0, hi = last;
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (arc[mid] <= d)
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}

// (segment, u) of a raw parameter.
CurvePlace split_param(const CurveBlock& b, float t) {
    const float folded = fold_into(t, static_cast<float>(b.segments), b.closed != 0);
    CurvePlace p;
    p.segment = static_cast<int>(folded);
    if (p.segment >= b.segments) {
        p.segment = b.segments - 1;
        p.u = 1.0f;
    } else {
        p.u = folded - static_cast<float>(p.segment);
    }
    return p;
}

} // namespace

float curve_fold(const CurveBlock& b, float distance) { return fold_into(distance, b.length, b.closed != 0); }

CurvePlace curve_locate(const CurveBlock& b, float d, int hint) {
    const float* arc = b.arc();
    const int last = b.sample_count() - 1;
    if (!(d > 0.0f)) return {0, 0.0f, 0};
    if (d >= arc[last]) return {b.segments - 1, 1.0f, last - 1};
    const int k = find_sample(b, d, hint);
    const float span = arc[k + 1] - arc[k];
    const float wanted = d - arc[k];
    const float f = span > 0.0f ? wanted / span : 0.0f;
    CurvePlace p;
    p.sample = k;
    p.segment = k / b.samples;
    const int j = k - p.segment * b.samples;
    const float u_lo = curve_sample_u(b, j), u_hi = curve_sample_u(b, j + 1);
    float u = u_lo + (u_hi - u_lo) * f;
    // Newton on arc(u_lo, u) = wanted, a fixed number of steps (the same work everywhere), kept in the sample. The
    // segment is read once and the speed at u_lo found once: each step evaluates the speed at u and at the midpoint.
    const CurveSegment seg = curve_segment(b, p.segment);
    const float speed_lo = curve_speed(seg, u_lo);
    for (int i = 0; i < kNewtonSteps; ++i) {
        const float speed = curve_speed(seg, u);
        if (!(speed > 0.0f)) break;
        u -= (curve_simpson(seg, u_lo, u, speed_lo, speed) - wanted) / speed;
        u = u < u_lo ? u_lo : (u > u_hi ? u_hi : u);
    }
    p.u = u;
    return p;
}

float curve_distance_at(const CurveBlock& b, int segment, float u) {
    int j = static_cast<int>(u * static_cast<float>(b.samples));
    j = j < 0 ? 0 : (j > b.samples - 1 ? b.samples - 1 : j);
    return b.arc()[segment * b.samples + j] + curve_arc_between(b, segment, curve_sample_u(b, j), u);
}

} // namespace detail

Vec3 Curve3::position_at_param(float t) const {
    if (block_ == nullptr) return {};
    const detail::CurvePlace p = detail::split_param(*block_, t);
    return detail::curve_eval(*block_, p.segment, p.u);
}

Vec3 Curve3::tangent_at_param(float t) const {
    if (block_ == nullptr) return {0, 0, -1};
    const detail::CurvePlace p = detail::split_param(*block_, t);
    return detail::curve_unit(detail::curve_derivative(*block_, p.segment, p.u), {0, 0, -1});
}

float Curve3::distance_at_param(float t) const {
    if (block_ == nullptr) return 0.0f;
    const detail::CurvePlace p = detail::split_param(*block_, t);
    return detail::curve_distance_at(*block_, p.segment, p.u);
}

float Curve3::param_at(float distance) const {
    if (block_ == nullptr) return 0.0f;
    const detail::CurvePlace p = detail::curve_locate(*block_, detail::curve_fold(*block_, distance), -1);
    return static_cast<float>(p.segment) + p.u;
}

} // namespace nnh
