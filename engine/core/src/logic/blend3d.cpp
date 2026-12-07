// The 3D forms that need more than one float operation per value (nnh/logic3d.hpp, spec 037 FR-5, FR-11): compiled
// with -ffp-contract=off, like src/math3d/, so the bits are the same on every system.

#include "nnh/logic3d.hpp"

namespace nnh {
namespace {

float lerp(float previous, float current, float alpha) { return previous + (current - previous) * alpha; }

} // namespace

Vec3 approach(Vec3 value, Vec3 target, float max_step) {
    if (!(max_step > 0)) return value;
    const Vec3 left = target - value;
    const float distance = length(left);
    if (!(distance > max_step)) return target;
    const float scale = max_step / distance;
    return {value.x + left.x * scale, value.y + left.y * scale, value.z + left.z * scale};
}

Vec3 blend(Vec3 previous, Vec3 current, float alpha) {
    return {lerp(previous.x, current.x, alpha), lerp(previous.y, current.y, alpha), lerp(previous.z, current.z, alpha)};
}

Quat blend(Quat previous, Quat current, float alpha) { return nlerp(previous, current, alpha); }

Transform3D blend(const Transform3D& previous, const Transform3D& current, float alpha) {
    Transform3D out;
    out.position = blend(previous.position, current.position, alpha);
    out.rotation = nlerp(previous.rotation, current.rotation, alpha);
    out.scale = blend(previous.scale, current.scale, alpha);
    return out;
}

} // namespace nnh
