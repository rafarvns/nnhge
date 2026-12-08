// The headroom probe's engine side (nnh/profile.hpp headroom_start, spec 038 FR-4 – FR-6, D70): a busy load right after
// each present point (game frames and paused ticks alike), a window meter per trial, the search, the log line and the
// remote record. Reached through the present hook only while a probe runs; Release reaches none of it.

#include "measure/headroom_run.hpp"

#include "core/engine_state.hpp"
#include "log/engine_channels.hpp"
#include "measure/busy.hpp"
#include "measure/frame_stamps.hpp"
#include "measure/headroom_search.hpp"
#include "nnh/log.hpp"

namespace nnh::detail {

void (*g_probe_finished)(const profile::HeadroomResult& result) = nullptr;

namespace {

using profile::HeadroomDesc;
using profile::HeadroomResult;
using profile::HeadroomState;

struct Probe {
    HeadroomDesc desc{};
    HeadroomSearch search{};
    profile::FrameMeter window{profile::MeterSettings{.strict = true}}; // the search measures on every system
    HeadroomResult result{};
    int position = 0;          // display frames of the current trial (settle, then window)
    bool fresh = false;        // the present point that started it: its interval carried no load
    bool overshoot = false;    // the current trial's load overshot its ask by more than a grid step
    std::int64_t asked = 0;    // the load asked for the frame now running
};

Probe g_probe;

bool judged() { return g_probe.desc.strict || profile::frames_judged(); }

void publish(HeadroomState state) {
    HeadroomResult& r = g_probe.result;
    r.state = state;
    r.windows = g_probe.search.windows();
    r.confirmations = g_probe.search.confirmations();
    r.losing = g_probe.search.losing();
    r.headroom = state == HeadroomState::Done && !r.losing ? g_probe.desc.grid * g_probe.search.best() : Duration{};
    if (!judged())
        r.verdict = profile::Verdict::MeasuredOnly;
    else
        r.verdict = state == HeadroomState::Done && !r.losing ? profile::Verdict::Pass : profile::Verdict::Fail;
}

void end(HeadroomState state) {
    publish(state);
    g_present_hook = nullptr;
    char line[profile::kMeterLineChars];
    profile::format(line, sizeof line, g_probe.result);
    NNH_LOG_INFO(app, "%s", line);
    if (g_probe_finished != nullptr) g_probe_finished(g_probe.result);
}

/// After each present point: the interval that ended (with the last load) joins the trial, then this frame's load.
void present_hook() {
    Probe& p = g_probe;
    ++p.result.frames;
    if (p.fresh) {
        p.fresh = false;
    } else {
        if (p.position++ >= p.desc.settle) p.window.add(profile::last_frame_interval());
        if (p.position >= p.desc.settle + p.desc.window) {
            const bool held = p.window.counts().frames > 0 && p.window.counts().slots_lost == 0;
            p.search.trial(held, p.overshoot);
            p.window.start();
            p.position = 0;
            p.overshoot = false;
            if (!p.search.running()) {
                end(p.search.state());
                return;
            }
            publish(HeadroomState::Running);
        }
    }
    p.asked = p.desc.grid.ns * p.search.step();
    if (p.asked <= 0) return;
    const std::int64_t spent = busy_for(p.asked);
    stamps_add_load(spent);
    if (spent - p.asked > p.desc.grid.ns) p.overshoot = true; // the clock, not the frame, is the limit
}

bool in_range(const HeadroomDesc& d) {
    return d.window >= 10 && d.window <= 600 && d.settle >= 0 && d.settle <= 120 && d.grid.ns >= 50'000 &&
           d.grid.ns <= 2'000'000 && d.max >= d.grid && d.max <= profile::kDisplaySlot && d.confirmations >= 0 &&
           d.confirmations <= 5;
}

} // namespace

bool probe_running() { return g_present_hook == &present_hook; }

} // namespace nnh::detail

namespace nnh::profile::detail::measure_api {

bool headroom_start(const HeadroomDesc& desc) {
    using namespace nnh::detail;
    if (!engine_initialized() || probe_running()) return false;
    if (!in_range(desc)) {
        NNH_LOG_WARN(app, "headroom: refused, a setting is out of range (window 10..600, settle 0..120, grid 0.05..2 ms, "
                          "max grid..one slot, confirmations 0..5)");
        return false;
    }
    g_probe = Probe{};
    g_probe.desc = desc;
    g_probe.search.start(static_cast<int>(desc.max.ns / desc.grid.ns), desc.confirmations);
    g_probe.result.grid = desc.grid;
    g_probe.fresh = true;
    publish(HeadroomState::Running);
    g_present_hook = &present_hook;
    return true;
}

void headroom_cancel() {
    using namespace nnh::detail;
    if (!probe_running()) return;
    end(HeadroomState::Cancelled);
}

HeadroomResult headroom_result() {
    using namespace nnh::detail;
    HeadroomResult r = g_probe.result;
    if (r.state == HeadroomState::Running && !probe_running()) r.state = HeadroomState::Cancelled; // init() since
    return r;
}

} // namespace nnh::profile::detail::measure_api
