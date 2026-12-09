#pragma once
// Spec 040 FR-9, FR-10 (D64): fades as one per-vertex alpha factor, linear in view z between vertices:
// alpha × clamp01(z·f[0] + f[1]) × clamp01(z·f[2] + f[3]), z = the vertex's view z (negative ahead). {0, 1} = a pair that
// is off. Depths here are along the view axis (positive ahead). Internal; pure (fades.cpp). -ffp-contract=off.

#include "gfx3d/gfx3d_state.hpp"

namespace nnh::detail {

/// The near fade's pair: 0 at the near plane, 1 at near + near_fade (> 0).
void near_fade_pair(float near_plane, float near_fade, float out[2]);
/// The distance fade's pair: 1 at `start`, 0 at `end` (> start).
void far_fade_pair(float start, float end, float out[2]);
/// Can the near fade be under 1 somewhere on a sphere at `depth` (its centre) of `radius`?
bool near_fade_bites(float near_plane, float near_fade, float depth, float radius);
/// Can the distance fade be under 1 somewhere on the sphere?
bool far_fade_bites(float start, float end, float depth, float radius);
/// A record's factors this frame: a pair for each fade that is on and can bite its sphere, {0, 1} otherwise.
/// @return true when either pair is on (the record is drawn blended this frame).
bool record_fades(const DrawRecord& record, float near_plane, float depth, float radius, float out[4]);

} // namespace nnh::detail
