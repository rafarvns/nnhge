#pragma once
// The comfort page's self-check (spec 041 FR-4, T6.2): the numbers of stereo over a seeded grid of cameras — parallax,
// its inverse, pixels per unit, the visible size, the intent helper, the comfort depth with limits — and the eyes'
// whole-pixel shifts, folded into one checksum. Pure: the console must print the PC's sum.

#include <cstdint>

namespace models {

inline constexpr int kComfortOps = 2000;
inline constexpr std::uint32_t kComfortGolden = 0x84ADFF09u; ///< recorded from pc-debug (tests/comfort.nnhs)

std::uint32_t comfort_sum();

} // namespace models
