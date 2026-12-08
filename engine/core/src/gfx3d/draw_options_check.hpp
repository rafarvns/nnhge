#pragma once
// Spec 040 FR-15: the checks of the presentation options of a draw and of a billboard, shared by gfx3d::draw and
// gfx3d::draw_billboard. Internal; pure (draw_options_check.cpp).

#include "nnh/gfx3d.hpp"

namespace nnh::detail {

/// nullptr when `options`' group and fades are valid, else what is wrong (for the assert): a group out of range, a
/// negative or non-finite near fade, non-finite fade distances, a distance fade whose end is not past its start, a
/// fade on a background draw. (submesh and material are checked by the caller, as before.)
const char* draw_options_problem(const DrawOptions3D& options);

/// nullptr when `billboard`'s own values are valid, else what is wrong: a size that isn't positive and finite, a
/// non-finite position, rotation or pivot, a facing out of range, a zero or non-finite axis for Axis facing.
const char* billboard_problem(const Billboard& billboard);

} // namespace nnh::detail
