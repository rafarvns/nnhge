// The nearest point of a curve (spec 042 FR-4, D72): the squared distance at every sample's position (evaluated, not
// stored), the best sample, then a fixed 24 steps of a golden-section search over the two sample intervals around it,
// in local terms (a sample index plus an offset in −1..1, so the parameter keeps its precision on long curves).
// -ffp-contract=off.

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh {
namespace detail {
namespace {

constexpr int kGoldenSteps = 24;
constexpr float kGolden = 0.618034f; // (√5 − 1) / 2

// Samples a scan visits: every sample of an open curve (0..last), the distinct ones of a closed curve (last ≡ 0).
int scan_count(const CurveBlock& b) { return b.closed != 0 ? b.sample_count() - 1 : b.sample_count(); }

// (segment, u) of sample k plus `frac` (0..1) of the next interval.
CurvePlace sample_place(const CurveBlock& b, int k, float frac) {
    const int total = b.segments * b.samples;
    if (b.closed != 0) k = ((k % total) + total) % total;
    CurvePlace p;
    if (k >= total) { // the end of an open curve
        p.segment = b.segments - 1;
        p.u = 1.0f;
        return p;
    }
    p.segment = k / b.samples;
    const int j = k - p.segment * b.samples;
    p.u = (static_cast<float>(j) + frac) / static_cast<float>(b.samples);
    p.sample = k;
    return p;
}

float d2_at(const CurveBlock& b, const CurvePlace& at, Vec3 p) {
    return length_squared(curve_eval(b, at.segment, at.u) - p);
}

// Sample k plus offset f (−1..1) as a place.
CurvePlace offset_place(const CurveBlock& b, int k, float f) {
    return f < 0.0f ? sample_place(b, k - 1, 1.0f + f) : sample_place(b, k, f);
}

float refine(const CurveBlock& b, int k, Vec3 p) {
    const int last = b.sample_count() - 1;
    const bool wrap = b.closed != 0;
    float lo = (wrap || k > 0) ? -1.0f : 0.0f;
    float hi = (wrap || k < last) ? 1.0f : 0.0f;
    float x1 = hi - kGolden * (hi - lo), x2 = lo + kGolden * (hi - lo);
    float f1 = d2_at(b, offset_place(b, k, x1), p), f2 = d2_at(b, offset_place(b, k, x2), p);
    for (int i = 0; i < kGoldenSteps; ++i) {
        if (f1 <= f2) {
            hi = x2;
            x2 = x1;
            f2 = f1;
            x1 = hi - kGolden * (hi - lo);
            f1 = d2_at(b, offset_place(b, k, x1), p);
        } else {
            lo = x1;
            x1 = x2;
            f1 = f2;
            x2 = lo + kGolden * (hi - lo);
            f2 = d2_at(b, offset_place(b, k, x2), p);
        }
    }
    CurvePlace best = offset_place(b, k, (lo + hi) * 0.5f);
    const CurvePlace at_sample = offset_place(b, k, 0.0f);
    if (d2_at(b, at_sample, p) < d2_at(b, best, p)) best = at_sample; // never worse than the sample itself
    const float d = curve_distance_at(b, best.segment, best.u);
    return curve_fold(b, d);
}

// The distance of sample k from sample `from`, walking `forwards` (closed curves wrap).
float walked(const CurveBlock& b, int from, int k, bool forwards) {
    const float* arc = b.arc();
    const float d = forwards ? arc[k] - arc[from] : arc[from] - arc[k];
    return d < 0.0f ? d + b.length : d;
}

} // namespace
} // namespace detail

float Curve3::nearest(Vec3 p) const {
    if (block_ == nullptr) return 0.0f;
    const detail::CurveBlock& b = *block_;
    int best_k = 0;
    float best = 0.0f;
    for (int k = 0, n = detail::scan_count(b); k < n; ++k) {
        const float d2 = detail::d2_at(b, detail::sample_place(b, k, 0.0f), p);
        if (k == 0 || d2 < best) {
            best = d2;
            best_k = k;
        }
    }
    return detail::refine(b, best_k, p);
}

float Curve3::nearest(Vec3 p, float near, float window) const {
    if (block_ == nullptr) return 0.0f;
    const detail::CurveBlock& b = *block_;
    if (!(window >= 0.0f)) window = 0.0f;
    if (window >= b.length) return nearest(p);
    const int k0 = detail::curve_locate(b, detail::curve_fold(b, near), -1).sample;
    const int n = detail::scan_count(b);
    const bool wrap = b.closed != 0;
    int best_k = k0;
    float best = detail::d2_at(b, detail::sample_place(b, k0, 0.0f), p);
    for (int dir = 0; dir < 2; ++dir) {
        const bool forwards = dir == 1;
        for (int i = 1; i < n; ++i) {
            int k = forwards ? k0 + i : k0 - i;
            if (!wrap && (k < 0 || k > n - 1)) break;
            if (wrap) k = ((k % n) + n) % n;
            if (detail::walked(b, k0, k, forwards) > window) break;
            const float d2 = detail::d2_at(b, detail::sample_place(b, k, 0.0f), p);
            if (d2 < best) {
                best = d2;
                best_k = k;
            }
        }
    }
    return detail::refine(b, best_k, p);
}

} // namespace nnh
