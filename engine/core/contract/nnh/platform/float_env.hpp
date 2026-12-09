#pragma once
/// @file nnh/platform/float_env.hpp
/// Platform contract — the floating-point environment (spec 037, decision D59): whether floats too small to be normal
/// ("subnormal") are treated as zero, as the 3DS's floating-point unit does, and the CPU's sticky flags that say it
/// happened. Implemented by every platform library, called only by nnh::core. Not for games (they use
/// <nnh/floats.hpp>). See docs/architecture/platforms.md.
///
/// **The one area callable before init() and after shutdown()**: these functions touch only the calling thread's
/// floating-point control word. Nothing allocates. The mode and the flags are per thread.

#include <cstdint>

namespace nnh::platform {

/// True when this system can treat subnormals as zero (results and operands). 3DS: true (always on, set by libctru for
/// every thread). PC and fake: true on x86 hosts with SSE math, false elsewhere.
bool float_flush_supported();

/// True when the calling thread treats subnormal results **and** operands as zero now.
bool float_flushing();

/// Turns the mode on or off for the calling thread and returns a token of what was there, for float_flush_restore().
/// Where float_flush_supported() is false, and on the 3DS (always on), this changes nothing.
std::uint32_t float_flush_set(bool flush);

/// Puts back the mode float_flush_set() found. The sticky flags are not touched.
void float_flush_restore(std::uint32_t token);

/// Sticky flags of the calling thread since the last call, then cleared.
enum FloatFlag : std::uint32_t {
    kFloatTinyResult = 1u << 0,       ///< a result was too small to be normal (made zero when flushing)
    kFloatSubnormalOperand = 1u << 1, ///< an operation read a subnormal operand (reported only when not flushing)
};
/// 0 where the system cannot tell (hosts without the mode). 3DS: FPSCR's cumulative bits (to be confirmed by the
/// console probe; its warning policy is Off until then).
std::uint32_t float_flags_take();

/// How core reports a game frame whose arithmetic met a subnormal (Debug/Development; spec 037 FR-15).
enum class SubnormalWarning : std::uint8_t {
    Off,  ///< count nothing, warn never (the 3DS for now)
    Once, ///< count every such frame, warn about the first (the simulator's default)
    All,  ///< count and warn about every such frame (NNH_SIM_SUBNORMAL_WARN=all)
};
SubnormalWarning float_subnormal_warning();

} // namespace nnh::platform
