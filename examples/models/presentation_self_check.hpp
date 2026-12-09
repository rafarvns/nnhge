#pragma once
// The presentation page's self-check (spec 040 FR-13): 2 000 seeded cameras; for each, facing_rotation (screen and
// axis facing) turns a make_quad's four corners at a point, and those corners go through to_screen in both eyes at a
// seeded slider; every result bit is folded into one checksum. The same golden on every host compiler and on the 3DS.
// Pure: no graphics; shared with tests/models_example/test_self_check.cpp.

#include <cstdint>

namespace models {

inline constexpr std::uint32_t kPresentationGolden = 0x02D1A0A8u; ///< recorded from the PC (pc-debug)
inline constexpr int kPresentationOps = 2000;

/// Runs the whole script. @return its checksum.
std::uint32_t presentation_sum();

} // namespace models
