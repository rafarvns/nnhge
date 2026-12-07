#pragma once
/// @file nnh/logic3d.hpp
/// The 3D forms of the deterministic game-logic kit (spec 037, decision D58): `approach`, `smooth` and `blend` for
/// `Vec3`, `blend` for `Quat` and `Transform3D`, and the checksum feeds of `Vec3` and `Quat`. The only header of the
/// kit that includes <nnh/math3d.hpp>: a 2D game that uses <nnh/smooth.hpp>, <nnh/checksum.hpp> or
/// <nnh/step_clock.hpp> never gets the 3D math through them. With this header included, `Stepped<Vec3>`,
/// `Stepped<Quat>` and `Stepped<Transform3D>` work, and `Checksum::add` takes a `Vec3` or a `Quat`. See
/// docs/api/logic3d.md.
///
/// **Experimental in 1.x.**
///
/// @code
/// camera_position = nnh::smooth(camera_position, wanted, 0.15f);   // lands on `wanted`, each coordinate by itself
/// nnh::Stepped<nnh::Transform3D> ship;                             // drawn between two logic steps
/// gfx3d::draw(mesh, material, nnh::to_mat4(ship.at(world.alpha())));
/// sum.add(ship.current.position).add(ship.current.rotation);
/// @endcode

#include "nnh/checksum.hpp"
#include "nnh/math3d.hpp"
#include "nnh/smooth.hpp"

namespace nnh {

/// `value` moved along the straight line towards `target` by at most `max_step`; exactly `target` once the distance is
/// within a step. One square root (correctly rounded on every system).
Vec3 approach(Vec3 value, Vec3 target, float max_step);

/// Each coordinate smoothed on its own, as `smooth(float, ...)`: each lands by itself.
constexpr Vec3 smooth(Vec3 value, Vec3 target, float factor, float snap = kSmoothSnap) {
    return {smooth(value.x, target.x, factor, snap), smooth(value.y, target.y, factor, snap),
            smooth(value.z, target.z, factor, snap)};
}

/// The value `alpha` (0–1) of the way from the previous step to the current one. For drawing.
Vec3 blend(Vec3 previous, Vec3 current, float alpha);
/// `nnh::nlerp`: the short way round, normalised (the rule the `Quat` tween uses too).
Quat blend(Quat previous, Quat current, float alpha);
/// Position and scale blended, the rotation as the `Quat` form.
Transform3D blend(const Transform3D& previous, const Transform3D& current, float alpha);

constexpr void nnh_checksum_feed(Checksum& c, Vec3 v) { c.add(v.x).add(v.y).add(v.z); }
constexpr void nnh_checksum_feed(Checksum& c, Quat q) { c.add(q.x).add(q.y).add(q.z).add(q.w); }

} // namespace nnh
