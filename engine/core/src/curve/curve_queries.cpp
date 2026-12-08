// Queries by distance (spec 042 FR-2, FR-3, D72): the position, the unit tangent and the frame. The frame is
// look_rotation's basis (detail::look_basis, shared so the two never disagree): right = the reference up × backward,
// up = backward × right; where the path runs along the reference up, the basis' own rule (up ±z). -ffp-contract=off.

#include "curve/curve_block.hpp"
#include "math3d/math3d_internal.hpp"

namespace nnh {
namespace detail {

CurveFrame curve_frame(const CurveBlock& b, const CurvePlace& at) {
    CurveFrame f;
    const CurveSegment seg = curve_segment(b, at.segment);
    f.position = curve_eval(seg, at.u);
    const Vec3 derivative = curve_derivative(seg, at.u);
    if (!usable(dot(derivative, derivative))) return f; // a standstill: the default basis
    const Vec3 tangent = curve_unit(derivative, {0, 0, -1});
    // look_basis falls back to a ±z up when the reference is parallel; if that is parallel too (a reference along z
    // and a path along z), +y is the reference, so the basis never divides by zero.
    Vec3 up = b.up;
    const Vec3 side = cross(up, tangent);
    if (!usable(dot(side, side))) {
        const Vec3 north = cross(Vec3{0, 0, 1}, tangent);
        if (!usable(dot(north, north))) up = Vec3{0, 1, 0};
    }
    Vec3 x, y, z;
    if (!look_basis(tangent, up, x, y, z)) return f;
    f.forward = -z;
    f.up = y;
    f.right = x;
    return f;
}

} // namespace detail

Vec3 Curve3::position_at(float distance) const {
    if (block_ == nullptr) return {};
    const detail::CurvePlace p = detail::curve_locate(*block_, detail::curve_fold(*block_, distance), -1);
    return detail::curve_eval(*block_, p.segment, p.u);
}

Vec3 Curve3::tangent_at(float distance) const {
    if (block_ == nullptr) return {0, 0, -1};
    const detail::CurvePlace p = detail::curve_locate(*block_, detail::curve_fold(*block_, distance), -1);
    return detail::curve_unit(detail::curve_derivative(*block_, p.segment, p.u), {0, 0, -1});
}

CurveFrame Curve3::frame_at(float distance) const {
    if (block_ == nullptr) return {};
    const detail::CurvePlace p = detail::curve_locate(*block_, detail::curve_fold(*block_, distance), -1);
    return detail::curve_frame(*block_, p);
}

} // namespace nnh
