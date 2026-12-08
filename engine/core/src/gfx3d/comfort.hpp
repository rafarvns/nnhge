#pragma once
// Stereo comfort (spec 041 FR-9 – FR-11, D67): the frame's eye separation with the back cap, the comfort depth (the
// cut: each eye's near plane) and the fade before it, the parallax of a depth in closed form. Internal; pure
// (comfort.cpp).
// For a perspective camera at slider s: K = 120 / tan(fov_y / 2) (= P[0][0] × 200), e = s × strength capped so that
// K e / f ≤ max_behind, parallax p(d) = K e (1/f − 1/d). -ffp-contract=off: the same bits everywhere.

#include "gfx3d/fades.hpp"
#include "nnh/gfx3d.hpp"

namespace nnh::detail {

/// Pixels per world unit at view depth 1 (perspective): P[0][0] × 200.
float stereo_k(const Camera3D& camera);
/// The eye separation a frame uses at `slider` (world units): slider × strength (focal / 20 when 0), capped by
/// max_behind; 0 when the frame draws one picture (slider ≤ 0, stereo off, orthographic).
float stereo_separation(const Camera3D& camera, float slider);
/// The frame's comfort pair at `slider` (fades.hpp ComfortPair): none without max_pop_out, in a one-picture frame or
/// when the comfort depth is not beyond the near plane.
ComfortPair comfort_pair(const Camera3D& camera, float slider);
/// Limits finite and ≥ 0 (set_camera's check).
bool comfort_limits_valid(const StereoSettings& stereo);

/// A frame's stereo numbers, for the readout and the 2D clamps.
struct StereoFrame {
    bool stereo = false;
    float k = 0;     ///< stereo_k
    float sep = 0;   ///< stereo_separation
    float focal = 0;
};
StereoFrame stereo_frame(const Camera3D& camera, float slider);
/// p(d) in closed form (d > 0); 0 in a one-picture frame.
float frame_parallax(const StereoFrame& frame, float depth);
/// The parallax of infinity, K e / f.
float frame_infinity(const StereoFrame& frame);

} // namespace nnh::detail
