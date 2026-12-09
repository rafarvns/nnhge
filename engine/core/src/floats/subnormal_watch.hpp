#pragma once
// The subnormal watch (spec 037 FR-15, D59): which game frames' arithmetic met a subnormal float, from the CPU's
// sticky flags read through the platform contract. Debug/Development only: app.cpp reaches it from branches Release
// discards, and the public queries (nnh/floats.hpp) are empty there.

#include <cstdint>

namespace nnh::detail {

/// nnh::init(): the count restarts; what init's own arithmetic left in the flags is dropped; says once when this host
/// cannot flush.
void subnormal_watch_reset();
/// Start of nnh::frame(): the flags belong to the game's code of `ended_frame` (0 = before the first frame). Counts
/// the frame and warns by the platform's policy.
void subnormal_watch_frame(std::uint64_t ended_frame);
/// After engine or platform work inside nnh::frame() (drawing, the window, paused ticks): its flags are not the game's.
void subnormal_watch_drop();
/// After game code that runs inside nnh::frame() (scene changes): its flags are kept for the frame being started.
void subnormal_watch_keep();

} // namespace nnh::detail
