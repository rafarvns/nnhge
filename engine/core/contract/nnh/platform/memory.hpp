#pragma once
/// @file nnh/platform/memory.hpp
/// Platform contract — raw memory per region. Implemented by every platform library, called only by
/// nnh::core (nnh::mem adds tags, stats and alignment on top). Not for games.

#include <cstddef>

#include "nnh/memory.hpp"

namespace nnh::platform {

/// Allocates `size` bytes in `region`, aligned to at least `align`. nullptr when the region is full.
/// Vram memory must not be written by the CPU on real hardware; core never writes into it.
void* region_alloc(MemRegion region, std::size_t size, std::size_t align);

/// Frees memory returned by region_alloc() for the same region.
void region_free(MemRegion region, void* pointer);

/// Total bytes available in the region on this system (0 = unknown / unlimited).
std::size_t region_capacity(MemRegion region);

/// Bytes the platform itself holds in `region` outside region_alloc() (spec 038 FR-13, D71): the render targets in
/// Vram on the 3DS, from the sizes and formats it creates them with; the simulator reports the 3DS's numbers for the
/// targets it simulates (D4). Core adds them to the region's stats under the engine tag "targets". Cheap; never
/// allocates.
std::size_t region_reserved(MemRegion region);

} // namespace nnh::platform
