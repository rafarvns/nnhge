#pragma once
// PC simulator 3D (spec 026, decision D41): internal pieces shared by video3d_pc.cpp and texels3d_pc.cpp.

#include "nnh/platform/video.hpp"
#include "raster3d.hpp"

namespace nnh::platform::pc {

/// A texture's RGBA pixels for the rasteriser (read back once, freed with the texture). Empty when unknown.
raster3d::TextureView texels3d(TextureHandle handle);

/// Spec 039: the texels a texture_update() wrote (RGBA rows `pitch` bytes apart), copied into the rasteriser's texels when
/// they were read back already (otherwise the first read-back sees them).
void texels3d_update(TextureHandle handle, int x, int y, int w, int h, const std::uint8_t* rgba, int pitch);

/// eyes_pc.cpp: frees the right eye's target and puts the top screen's own back (video3d_shutdown).
void eyes_shutdown();

/// Spec 038: 3D is on (between video3d_init() and video3d_shutdown()); measure_pc.cpp reports the eye targets' VRAM.
/// Defined in measure_pc.cpp, not here: a 2D game calls region_reserved() too and must link no 3D code (spec 026 AC-9,
/// ctest hello_links_no_3d). video3d_pc.cpp sets it.
bool eye_targets_on();
void set_eye_targets_on(bool on);

} // namespace nnh::platform::pc
