#pragma once
// Internals shared by the 3D shape tests (spec 042): the unit vector without an assert. Included only by
// src/collision3d/*.cpp (-ffp-contract=off).

#include "nnh/collision3d.hpp"

namespace nnh::collision::detail3d {

/// `v` with length 1, or (0, 0, 0) when it is zero, tiny or not finite.
Vec3 unit_or_zero(Vec3 v);

} // namespace nnh::collision::detail3d
