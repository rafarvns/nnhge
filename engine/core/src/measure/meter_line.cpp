// The meter's line (nnh/profile.hpp FrameMeter::format, spec 038 FR-2). Integers only: the PC and the console print the
// same text for the same times.

#include <cstdio>

#include "measure/line_text.hpp"
#include "nnh/profile.hpp"

namespace nnh::profile {
namespace {

const char* verdict_words(Verdict v) {
    switch (v) {
    case Verdict::Pass: return "60 Hz PASS";
    case Verdict::Fail: return "60 Hz FAIL";
    case Verdict::MeasuredOnly: return "60 Hz PASS (measured only)";
    case Verdict::None: break;
    }
    return "no frames";
}

} // namespace

int FrameMeter::format(char* out, std::size_t size, const char* label) const {
    if (size == 0) return 0;
    const std::size_t room = size < kMeterLineChars ? size : kMeterLineChars;
    const char* sep = label != nullptr ? ": " : "";
    if (label == nullptr) label = "";
    if (counts_.frames == 0) {
        return nnh::detail::line_finish(out, size, std::snprintf(out, room, "%s%sno frames", label, sep));
    }
    char worst[16];
    char avg[16];
    nnh::detail::ms_text(worst, sizeof worst, counts_.worst, 1);
    nnh::detail::ms_text(avg, sizeof avg, counts_.average(), 1);
    const int n = std::snprintf(out, room, "%s%s%d frames, %d slots lost, %d late, %d stalls, worst %s ms, avg %s ms: %s",
                                label, sep, counts_.frames, counts_.slots_lost, counts_.late, counts_.stalls, worst,
                                avg, verdict_words(verdict()));
    return nnh::detail::line_finish(out, size, n);
}

} // namespace nnh::profile
