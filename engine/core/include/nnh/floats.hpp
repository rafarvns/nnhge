#pragma once
/// @file nnh/floats.hpp
/// Tiny floats, the same on the PC as on the console (spec 037, decision D59). The 3DS treats **subnormal** floats
/// (below about 1.2e-38) as zero; a PC keeps them unless told otherwise. The simulator can tell it
/// (`NNH_SIM_SUBNORMALS=flush`; see docs/api/simulator.md for the default); this header gives the same mode to code
/// that runs without `nnh::init()` (a game's host unit tests) and says when a frame met such a value. See
/// docs/api/floats.md and docs/guides/determinism.md.
///
/// **Experimental in 1.x.**
///
/// @code
/// void test_camera_settles() {
///     const nnh::floats::FlushScope like_the_console;            // for this scope, on this thread
///     (void)nnh::floats::take_subnormal();                       // forget what happened before
///     for (int i = 0; i < 2000; ++i) camera.update(target);
///     CHECK(!nnh::floats::take_subnormal());                     // nothing got too small on the way
/// }
/// @endcode

#include <cstdint>

#include "nnh/build.hpp"

namespace nnh::floats {

/// True when this system can treat subnormals as zero: the 3DS (always does), x86 PCs. False on other hosts for now
/// (the simulator then runs without the mode and says so once in the log).
bool flush_supported();

/// True when the calling thread treats subnormal results and operands as zero now.
bool flushing();

/// For its lifetime, the calling thread treats subnormals as zero (or keeps them, with `false`); the destructor puts
/// back what was there. Scopes nest. On the 3DS, and on hosts that cannot, it changes nothing. A game's own threads on
/// the PC start with the host's mode: give each one a scope.
class FlushScope {
public:
    explicit FlushScope(bool flush = true);
    ~FlushScope();
    FlushScope(const FlushScope&) = delete;
    FlushScope& operator=(const FlushScope&) = delete;

private:
    std::uint32_t previous_;
};

/// Game frames whose arithmetic met a subnormal since `nnh::init()`.
struct SubnormalStats {
    std::uint32_t frames = 0;      ///< how many frames
    std::uint64_t first_frame = 0; ///< `nnh::frame_count()` of the first (0 = before the first frame); 0 when none
    std::uint64_t last_frame = 0;  ///< and of the latest
};

namespace detail {
SubnormalStats subnormal_stats();
bool take_subnormal();
} // namespace detail

/// The count the simulator keeps in Debug and Development (a frame is counted when the next one starts; paused ticks
/// and the engine's own drawing are not the game's and are left out). Release, and the 3DS for now: always `{}`.
/// To check it in a `.nnhs` script, copy `frames` into an int each frame and declare `live::watch("fp/subnormals", &it)`.
inline SubnormalStats subnormal_stats() {
    if constexpr (build::kDevToolsEnabled) {
        return detail::subnormal_stats();
    } else {
        return {};
    }
}

/// "Did this thread's arithmetic meet a subnormal since the last call?" — for a host test around the code it suspects.
/// While flushing, a result made zero is seen, a subnormal operand read as zero (a constant, a value from a file) is
/// not; while not flushing both are. Release: always false. (On the 3DS the answer comes from the console's status
/// flags and is unconfirmed until the console probe of spec 037 has run.)
inline bool take_subnormal() {
    if constexpr (build::kDevToolsEnabled) {
        return detail::take_subnormal();
    } else {
        return false;
    }
}

} // namespace nnh::floats
