#pragma once
// The VRAM the 3DS's render targets hold (spec 038 FR-13, D71), from the sizes and formats the 3DS backend creates
// them with: citro2d's screen targets (RGBA8 + a 16-bit depth buffer) and, with 3D on, the top screen's two eye
// targets (RGBA8 + DEPTH24_STENCIL8) in place of citro2d's top one. The simulator reports the same numbers (D4).

#include <cstddef>

namespace nnh::platform::shared {

/// Bytes of a w × h target with `color` and `depth` bytes per pixel.
constexpr std::size_t target_bytes(int w, int h, int color, int depth) {
    return static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * static_cast<std::size_t>(color + depth);
}

inline constexpr std::size_t kTop2DTargetBytes = target_bytes(240, 400, 4, 2);    // C2D_CreateScreenTarget(GFX_TOP)
inline constexpr std::size_t kBottom2DTargetBytes = target_bytes(240, 320, 4, 2); // C2D_CreateScreenTarget(GFX_BOTTOM)
inline constexpr std::size_t kEye3DTargetBytes = target_bytes(240, 400, 4, 4);    // video3d_3ds.cpp, one per eye

/// The VRAM held by the targets: 2D only, or with 3D on (two eye targets replace the top 2D one).
constexpr std::size_t vram_target_bytes(bool three_d) {
    return three_d ? 2 * kEye3DTargetBytes + kBottom2DTargetBytes : kTop2DTargetBytes + kBottom2DTargetBytes;
}

} // namespace nnh::platform::shared
