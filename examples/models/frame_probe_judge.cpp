// AC-4 of spec 038 judged by the example itself (frame_probe_scene.hpp judge_probes), so the console run is yes or no.

#include <cstdio>

#include "frame_probe_scene.hpp"

namespace {

using nnh::profile::HeadroomResult;

std::int64_t abs64(std::int64_t v) { return v < 0 ? -v : v; }
double ms(std::int64_t ns) { return static_cast<double>(ns) / 1e6; }

} // namespace

bool judge_probes(const HeadroomResult (&kept)[kProbeKept], int count, char* line, int size) {
    if (count < kProbeKept) {
        std::snprintf(line, static_cast<std::size_t>(size), "probe: judge needs %d kept results, has %d: FAIL",
                      kProbeKept, count);
        return false;
    }
    bool done = true;
    bool measured_only = false;
    int longest = 0;
    std::int64_t grid = 0;
    for (const HeadroomResult& r : kept) {
        done = done && r.state == nnh::profile::HeadroomState::Done && !r.losing;
        measured_only = measured_only || r.verdict == nnh::profile::Verdict::MeasuredOnly;
        if (r.frames > longest) longest = r.frames;
        if (r.grid.ns > grid) grid = r.grid.ns;
    }
    const std::int64_t agree = abs64(kept[0].headroom.ns - kept[1].headroom.ns);
    const std::int64_t load = kept[0].headroom.ns - kept[2].headroom.ns;
    const std::int64_t ship_running = kept[4].headroom.ns - kept[3].headroom.ns;
    const std::int64_t ship_held = kept[5].headroom.ns - kept[6].headroom.ns;
    const bool pass = done && agree <= grid && abs64(load - 2'000'000) <= grid &&
                      abs64(ship_running - ship_held) <= grid && longest <= 1800;
    const char* verdict = measured_only ? "PASS (measured only)" : pass ? "PASS" : "FAIL";
    std::snprintf(line, static_cast<std::size_t>(size),
                  "probe: judge agree %.2f load %.2f ship %.2f/%.2f grid %.2f ms, %d frames: %s",
                  ms(agree), ms(load), ms(ship_running), ms(ship_held), ms(grid), longest, verdict);
    return pass || measured_only;
}
