// The frame meter (nnh/profile.hpp, spec 038 FR-1, FR-2): pure arithmetic over given frame times, any build. Linked
// only when a game calls it.

#include "measure/slot_rule.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/profile.hpp"

namespace nnh::profile {

bool frames_judged() { return build::flavor() != build::Flavor::Debug && platform::frame_times_judged(); }

void FrameMeter::start() {
    reset();
    running_ = true;
}

void FrameMeter::stop() { running_ = false; }

void FrameMeter::reset() {
    counts_ = MeterCounts{};
    skip_ = 0;
}

void FrameMeter::skip(int frames) {
    if (frames > 0) skip_ += frames;
}

void FrameMeter::add(Duration frame) {
    if (!running_ || frame.ns <= 0) return;
    if (skip_ > 0) {
        --skip_;
        ++counts_.skipped;
        return;
    }
    const nnh::detail::SlotFrame f = nnh::detail::classify_frame(frame);
    ++counts_.frames;
    counts_.slots += f.slots;
    counts_.slots_lost += f.slots - 1;
    if (f.late) ++counts_.late;
    if (f.stall) ++counts_.stalls;
    counts_.total += frame;
    if (frame > counts_.worst) counts_.worst = frame;
}

Verdict FrameMeter::verdict() const { return nnh::detail::judge(counts_, settings_.strict || frames_judged()); }

bool FrameMeter::passed() const {
    const Verdict v = verdict();
    return v == Verdict::Pass || v == Verdict::MeasuredOnly;
}

} // namespace nnh::profile
