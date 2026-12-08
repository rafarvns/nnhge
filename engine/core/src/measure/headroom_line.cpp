// The headroom probe's line (nnh/profile.hpp format(HeadroomResult), spec 038 FR-6). Pure: compiled into the nnh tool
// too, so the script runner prints the console's text.

#include "measure/line_text.hpp"
#include "nnh/profile.hpp"

namespace nnh::profile {

int format(char* out, std::size_t size, const HeadroomResult& r) {
    if (size == 0) return 0;
    const std::size_t room = size < kMeterLineChars ? size : kMeterLineChars;
    char headroom[16];
    char grid[16];
    nnh::detail::ms_text(headroom, sizeof headroom, r.headroom, 2);
    nnh::detail::ms_text(grid, sizeof grid, r.grid, 2);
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
    return nnh::detail::line_finish(out, size, n);
}

} // namespace nnh::profile
