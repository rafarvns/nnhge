#pragma once
// The example's self-check (spec 037 AC-9, FR-3): 100,000 mixed operations of the kit's tools — the generator, the
// hash, the smoothers, step clocks and blends, the 3D forms — every result folded into one nnh::Checksum. The golden
// is the same in the simulator, on every host compiler and on the 3DS. Pure; also compiled into nnh_tests
// (tests/determinism_example/test_self_check.cpp).

#include <cstdint>

inline constexpr std::uint32_t kDeterminismGolden = 0x56A3FAFDu; // recorded at T7.2 from pc-debug

/// The sum of `operations` mixed operations from a fixed seed.
std::uint32_t determinism_self_check(int operations = 100000);
