#pragma once
// Fuzz target of curves and cursors (spec 042 T2.4, constitution X; fuzz_curve_ops.cpp): a description from the bytes
// (raw float bits, or bounded coordinates inside the documented range), then queries and cursor steps from the rest.
// Creation never crashes; a curve made from bounded points answers finite values; a broken promise aborts.

#include <cstddef>
#include <cstdint>

namespace nnh::fuzz {

int curve_ops_target(const std::uint8_t* data, std::size_t size);

} // namespace nnh::fuzz
