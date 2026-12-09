#pragma once
// Fuzz target for the read-ahead ring (D75, engine/platforms/shared/read_ahead_ring.hpp): its own header, like the other
// operation-stream targets.

#include <cstddef>
#include <cstdint>

namespace nnh::fuzz {

/// Bytes -> a file size, a chunk size and count, an optional loop, then a stream of consumer reads (going on, seeking,
/// any size, a loop's wrap) and producer steps (claims, fills that succeed, fail or end later). Aborts when a read the
/// ring serves differs from reading the file (bytes or count), when a read waits with no fill in flight (the 3DS would
/// wait forever), or when a closed ring still holds a fill.
int read_ahead_target(const std::uint8_t* data, std::size_t size);

} // namespace nnh::fuzz
