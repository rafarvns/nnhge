// One segment of the centripetal Catmull-Rom spline (spec 042 FR-1, D72): Barry and Goldman's pyramid and its
// derivative, in segment-local terms (points minus P1, knots minus t1: with world coordinates in the thousands, world
// terms lose up to 5 % of a short step to rounding, as the first game measured), and Simpson's rule on the speed.
// Only + − × ÷ and correctly rounded square roots, in a fixed order; -ffp-contract=off.

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh::detail {
namespace {

// a × wa + b × wb, component by component, in a fixed order.
Vec3 blend(Vec3 a, float wa, Vec3 b, float wb) { return a * wa + b * wb; }

} // namespace

Vec3 curve_point(const CurveBlock& b, int i) {
    const Vec3* p = b.points();
    const int n = b.count;
    if (b.closed != 0) return p[((i % n) + n) % n];
    if (i < 0) return p[0] * 2.0f - p[1];                // mirrored before the start
    if (i >= n) return p[n - 1] * 2.0f - p[n - 2];       // and after the end
    return p[i];
}

CurveSegment curve_segment(const CurveBlock& b, int s) {
    CurveSegment l;
    l.origin = curve_point(b, s);
    l.p0 = curve_point(b, s - 1) - l.origin;
    l.p2 = curve_point(b, s + 1) - l.origin;
    l.p3 = curve_point(b, s + 2) - l.origin;
    const float* k = b.knots();
    l.t0 = -k[s];
    l.t2 = k[s + 1];
    l.t3 = k[s + 1] + k[s + 2];
    return l;
}

Vec3 curve_eval(const CurveSegment& l, float u) {
    const Vec3 p1{};
    const float t0 = l.t0, t1 = 0.0f, t2 = l.t2, t3 = l.t3;
    const float t = t2 * u;
    const Vec3 a1 = blend(l.p0, (t1 - t) / (t1 - t0), p1, (t - t0) / (t1 - t0));
    const Vec3 a2 = blend(p1, (t2 - t) / (t2 - t1), l.p2, (t - t1) / (t2 - t1));
    const Vec3 a3 = blend(l.p2, (t3 - t) / (t3 - t2), l.p3, (t - t2) / (t3 - t2));
    const Vec3 b1 = blend(a1, (t2 - t) / (t2 - t0), a2, (t - t0) / (t2 - t0));
    const Vec3 b2 = blend(a2, (t3 - t) / (t3 - t1), a3, (t - t1) / (t3 - t1));
    return l.origin + blend(b1, (t2 - t) / (t2 - t1), b2, (t - t1) / (t2 - t1));
}

Vec3 curve_derivative(const CurveSegment& l, float u) {
    // The pyramid differentiated by t (each level: the difference quotient plus the blended derivatives below), then
    // × dt/du = t2.
    const Vec3 p1{};
    const float t0 = l.t0, t1 = 0.0f, t2 = l.t2, t3 = l.t3;
    const float t = t2 * u;
    const Vec3 a1 = blend(l.p0, (t1 - t) / (t1 - t0), p1, (t - t0) / (t1 - t0));
    const Vec3 a2 = blend(p1, (t2 - t) / (t2 - t1), l.p2, (t - t1) / (t2 - t1));
    const Vec3 a3 = blend(l.p2, (t3 - t) / (t3 - t2), l.p3, (t - t2) / (t3 - t2));
    const Vec3 da1 = (p1 - l.p0) / (t1 - t0), da2 = (l.p2 - p1) / (t2 - t1), da3 = (l.p3 - l.p2) / (t3 - t2);
    const Vec3 b1 = blend(a1, (t2 - t) / (t2 - t0), a2, (t - t0) / (t2 - t0));
    const Vec3 b2 = blend(a2, (t3 - t) / (t3 - t1), a3, (t - t1) / (t3 - t1));
    const Vec3 db1 = (a2 - a1) / (t2 - t0) + blend(da1, (t2 - t) / (t2 - t0), da2, (t - t0) / (t2 - t0));
    const Vec3 db2 = (a3 - a2) / (t3 - t1) + blend(da2, (t3 - t) / (t3 - t1), da3, (t - t1) / (t3 - t1));
    const Vec3 dt = (b2 - b1) / (t2 - t1) + blend(db1, (t2 - t) / (t2 - t1), db2, (t - t1) / (t2 - t1));
    return dt * t2;
}

float curve_speed(const CurveSegment& l, float u) { return length(curve_derivative(l, u)); }

float curve_simpson(const CurveSegment& l, float a, float b_u, float speed_a, float speed_b) {
    const float mid = (a + b_u) * 0.5f;
    const float sum = (speed_a + curve_speed(l, mid) * 4.0f) + speed_b;
    return (b_u - a) / 6.0f * sum;
}

Vec3 curve_eval(const CurveBlock& b, int s, float u) { return curve_eval(curve_segment(b, s), u); }
Vec3 curve_derivative(const CurveBlock& b, int s, float u) { return curve_derivative(curve_segment(b, s), u); }
float curve_speed(const CurveBlock& b, int s, float u) { return curve_speed(curve_segment(b, s), u); }

float curve_arc_between(const CurveBlock& b, int s, float a, float b_u) {
    const CurveSegment l = curve_segment(b, s);
    return curve_simpson(l, a, b_u, curve_speed(l, a), curve_speed(l, b_u));
}

Vec3 curve_unit(Vec3 v, Vec3 fallback) {
    const float l2 = dot(v, v);
    if (!usable(l2)) return fallback;
    const float l = sqrt_ieee(l2);
    return {v.x / l, v.y / l, v.z / l};
}

} // namespace nnh::detail
