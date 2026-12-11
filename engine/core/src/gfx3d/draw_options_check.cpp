// Spec 040 FR-15 (draw_options_check.hpp): the presentation options' checks. Finite tests on the bits, so they hold
// with -ffast-math-like flags too.

#include "gfx3d/draw_options_check.hpp"

#include <bit>
#include <cstdint>

namespace nnh::detail {
namespace {

bool finite(float f) { return (std::bit_cast<std::uint32_t>(f) & 0x7F800000u) != 0x7F800000u; }

} // namespace

const char* draw_options_problem(const DrawOptions3D& o) {
    if (static_cast<int>(o.group) > static_cast<int>(DrawGroup3D::Overlay)) return "a draw group out of range";
    if (!finite(o.near_fade) || !finite(o.fade_start) || !finite(o.fade_end)) return "a fade distance isn't finite";
    if (o.near_fade < 0.0f) return "near_fade is negative";
    const bool distance_fade = o.fade_start != 0.0f || o.fade_end != 0.0f;
    if (distance_fade && !(o.fade_end > o.fade_start)) return "fade_end isn't past fade_start";
    if (o.group == DrawGroup3D::Background && (o.near_fade > 0.0f || distance_fade))
        return "a background draw takes no fade";
    if (!finite(o.saturation) || o.saturation > 1.0f || (o.saturation < 0.0f && o.saturation != -1.0f))
        return "saturation must be 0..1 (or -1: the screen's)"; // spec 040 part B
    return nullptr;
}

const char* billboard_problem(const Billboard& b) {
    if (!finite(b.size.x) || !finite(b.size.y) || !(b.size.x > 0.0f) || !(b.size.y > 0.0f))
        return "the size must be positive";
    if (!finite(b.position.x) || !finite(b.position.y) || !finite(b.position.z)) return "the position isn't finite";
    if (!finite(b.rotation) || !finite(b.pivot.x) || !finite(b.pivot.y)) return "rotation or pivot isn't finite";
    if (static_cast<int>(b.facing) > static_cast<int>(Facing3D::Axis)) return "a facing out of range";
    if (b.facing == Facing3D::Axis) {
        const float l2 = (b.axis.x * b.axis.x + b.axis.y * b.axis.y) + b.axis.z * b.axis.z;
        if (!finite(l2) || !(l2 > 1e-12f)) return "the axis must be non-zero and finite";
    }
    return nullptr;
}

} // namespace nnh::detail
