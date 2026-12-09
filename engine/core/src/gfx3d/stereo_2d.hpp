#pragma once
// The 3D pass's side of 2D at a stereo depth (spec 041, layer_depth.cpp). Internal.

#include <cstdint>

#include "gfx/gfx_state.hpp"
#include "nnh/gfx3d.hpp"

namespace nnh::detail {

/// Before the left eye of a stereo frame: moves the built top pass's items by their left eye's shift and fills each
/// split's move per eye (`pass.splits` entries each). @return false (nothing moved, nothing written to the items'
/// deltas) when no 2D has a depth this frame: then the frame draws its 2D exactly as without spec 041.
bool stereo_2d_left(const Camera3D& camera, float slider, const Pass2D& pass, std::int16_t* split_dx_left,
                    std::int16_t* split_dx_right);
/// Before the right eye: moves the items from the left eye's place to the right eye's.
void stereo_2d_right(const Pass2D& pass);

} // namespace nnh::detail
