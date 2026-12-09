#pragma once
// The busy load (spec 038 FR-7), shared by profile::busy() and the headroom probe.

#include <cstdint>

namespace nnh::detail {

/// Spins on the platform clock for `ns` nanoseconds. @return the time it took by the clock (≥ ns unless the clock
/// stopped moving).
std::int64_t busy_for(std::int64_t ns);

} // namespace nnh::detail
