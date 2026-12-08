// The meter's and the probe's log lines (nnh/profile.hpp, spec 038 FR-2, FR-6). Integers only: the PC and the console
// print the same text for the same times.

#include <cstdio>

#include "nnh/profile.hpp"

namespace nnh::profile {
namespace {

/// Milliseconds with `decimals` (1 or 2) digits, rounded half up: "17.4", "0.25".
void ms_text(char* out, std::size_t size, Duration d, int decimals) {
    const std::int64_t unit = decimals == 2 ? 10'000 : 100'000;
    const std::int64_t scale = decimals == 2 ? 100 : 10;
    const std::int64_t v = d.ns < 0 ? 0 : (d.ns + unit / 2) / unit;
    std::snprintf(out, size, decimals == 2 ? "%lld.%02lld" : "%lld.%lld", static_cast<long long>(v / scale),
                  static_cast<long long>(v % scale));
}

const char* verdict_words(Verdict v) {
    switch (v) {
    case Verdict::Pass: return "60 Hz PASS";
    case Verdict::Fail: return "60 Hz FAIL";
    case Verdict::MeasuredOnly: return "60 Hz PASS (measured only)";
    case Verdict::None: break;
    }
    return "no frames";
}

int finish(char* out, std::size_t size, int written) {
    if (size == 0) return 0;
    const int cap = static_cast<int>(size < kMeterLineChars ? size : kMeterLineChars) - 1;
    if (written < 0) written = 0;
    if (written > cap) {
        written = cap;
        out[cap] = '\0';
    }
    return written;
}

} // namespace

int FrameMeter::format(char* out, std::size_t size, const char* label) const {
    if (size == 0) return 0;
    const std::size_t room = size < kMeterLineChars ? size : kMeterLineChars;
    const char* sep = label != nullptr ? ": " : "";
    if (label == nullptr) label = "";
    if (counts_.frames == 0) return finish(out, size, std::snprintf(out, room, "%s%sno frames", label, sep));
    char worst[16];
    char avg[16];
    ms_text(worst, sizeof worst, counts_.worst, 1);
    ms_text(avg, sizeof avg, counts_.average(), 1);
    const int n = std::snprintf(out, room, "%s%s%d frames, %d slots lost, %d late, %d stalls, worst %s ms, avg %s ms: %s",
                                label, sep, counts_.frames, counts_.slots_lost, counts_.late, counts_.stalls, worst,
                                avg, verdict_words(verdict()));
    return finish(out, size, n);
}

int format(char* out, std::size_t size, const HeadroomResult& r) {
    if (size == 0) return 0;
    const std::size_t room = size < kMeterLineChars ? size : kMeterLineChars;
    char headroom[16];
    char grid[16];
    ms_text(headroom, sizeof headroom, r.headroom, 2);
    ms_text(grid, sizeof grid, r.grid, 2);
    const char* measured = r.verdict == Verdict::MeasuredOnly ? " measured only" : "";
    int n = 0;
    switch (r.state) {
    case HeadroomState::Idle: n = std::snprintf(out, room, "headroom: idle"); break;
    case HeadroomState::Running: n = std::snprintf(out, room, "headroom: running"); break;
    case HeadroomState::Cancelled: n = std::snprintf(out, room, "headroom: cancelled"); break;
    case HeadroomState::Inconclusive:
        n = std::snprintf(out, room, "headroom: inconclusive (grid %s ms, %d windows, %d frames)%s", grid, r.windows,
                          r.frames, measured);
        break;
    case HeadroomState::Done:
        if (r.losing) {
            n = std::snprintf(out, room, "headroom: none, the frame loses slots without load (%d windows, %d frames)%s",
                              r.windows, r.frames, measured);
        } else {
            n = std::snprintf(out, room, "headroom: %s ms (grid %s ms, %d confirmations, %d windows, %d frames)%s",
                              headroom, grid, r.confirmations, r.windows, r.frames, measured);
        }
        break;
    }
    return finish(out, size, n);
}

} // namespace nnh::profile
