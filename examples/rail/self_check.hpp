#pragma once
// The rail example's self-check (spec 042 AC-9, FR-7, FR-16): 50,000 operations of the spec's pieces — curve queries,
// cursor steps, shape tests, Vec3 and Quat tweens — folded into one checksum that must be the same on the PC, the
// Linux VM and the 3DS. Its course is built in code (an asset edit never changes the sum); nothing allocates once the
// pieces are made (`new_calls` counts operator new during the operations, with COUNT_NEW).

#include <cstdint>

inline constexpr std::uint32_t kRailGolden = 0x394CAD74u; // recorded from the PC run; Linux and the console must match
inline constexpr int kRailOperations = 50000;

struct RailCheck {
    std::uint32_t sum = 0;
    int operations = 0;
    std::uint64_t new_calls = 0; ///< operator new during the operations (Debug/Development with COUNT_NEW)
};

RailCheck rail_self_check();
