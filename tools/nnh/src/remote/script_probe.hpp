#pragma once
// The headroom line of a script (spec 038 FR-6; script_probe.cpp), for script_parser.cpp and the runner:
//   headroom [window N] [grid MS] [strict] [expect >= MS] [within N]
// A barrier: the runner sends a Probe message at the clock, waits for the ProbeResult record (at most `within` frames,
// default 3600) and prints the console's line; the clock goes on after the frame it ended (or at it, while paused).
// `expect >= MS` fails the script when a judged (or strict) result is below MS or inconclusive; a measured-only result
// (the simulator, a Debug build) passes and says so. Allowed while the script has the game paused (D52: paused ticks
// are display frames for the probe).

#include <string>
#include <vector>

#include "remote/probe_wire.hpp"
#include "remote/script.hpp"
#include "remote/script_tokens.hpp"

namespace nnh::tool::remote {

inline constexpr std::uint32_t kHeadroomDefaultWithin = 3600;

/// Fills a Headroom step from its arguments. @return "" or the error.
std::string read_headroom_arguments(const std::vector<Token>& a, Step& step);

/// What the step asks the console for (its window, grid and strict; the engine's defaults for the rest).
detail::remote::ProbeAsk headroom_ask(const Step& step);

/// The console's line for a ProbeResult ("headroom: 3.25 ms (grid 0.25 ms, ...)"), the engine's own text.
std::string headroom_line(const detail::remote::ProbeRecord& record);

/// The verdict of a ProbeResult against a step's `expect >= MS`: "" passes, else why it failed.
std::string headroom_check(const Step& step, const detail::remote::ProbeRecord& record);

} // namespace nnh::tool::remote
