// The runner's side of the headroom probe (spec 038 FR-6): a script's `headroom` line is a barrier — the Probe message at
// the clock, then the ProbeResult record (the console's line printed, `expect >= MS` checked) — and a typed `headroom`
// sends the message and prints the line when the record comes.

#include "remote/script_probe.hpp"
#include "remote/script_runner.hpp"

#include "nnh/profile.hpp"

namespace nnh::tool::remote {

bool ScriptRunner::probe_step_due() const {
    const Segment& seg = segments_[segment_];
    return seg.until.command == Command::Headroom && next_event_ == seg.events.size() && probe_started_ != segment_ + 1;
}

void ScriptRunner::start_probe_step(const Step& step, std::uint32_t frame) {
    probe_started_ = segment_ + 1;
    wire::Message m = detail::remote::probe_start_message(headroom_ask(step));
    m.frame = frame;
    send(m, step.line, "");
    probe_ = ProbeStepState{.active = true, .step = step, .seq = seq_, .wait_to = frame + step.frames};
}

void ScriptRunner::typed_probe(const Step& step) {
    std::uint32_t from = last_frame_ + kTypedDelay;
    if (last_sent_frame_ > from) from = last_sent_frame_;
    wire::Message m = detail::remote::probe_start_message(headroom_ask(step));
    m.frame = from;
    send(m, step.line, "");
    notes_.push_back("headroom: probing (about 12 s at the defaults; keep the scene steady)");
}

void ScriptRunner::probe_record(const Record& record) {
    detail::remote::ProbeRecord r;
    if (!detail::remote::decode_probe_result(record.payload.data(), static_cast<std::uint32_t>(record.payload.size()), r)) {
        problem(0, "the console sent a ProbeResult nnh can't read");
        return;
    }
    if (options_.interactive) {
        notes_.push_back(headroom_line(r));
        return;
    }
    if (!probe_.active || r.seq != probe_.seq) return; // an answer to an earlier message
    probe_.active = false;
    notes_.push_back("line " + std::to_string(probe_.step.line) + ": " + headroom_line(r));
    const std::string why = headroom_check(probe_.step, r);
    if (!why.empty()) {
        finish(Verdict::Fail, probe_.step.line, why);
        return;
    }
    if (probe_.step.minimum_us < 0 && r.state == static_cast<std::uint8_t>(profile::HeadroomState::Inconclusive)) {
        notes_.push_back("line " + std::to_string(probe_.step.line) + ": warning: the probe was inconclusive");
    }
    // The clock goes on after the frame it ended; while paused, at it (the game waits to run that frame).
    ++segment_;
    begin_segment(probe_.step.paused ? r.frame : r.frame + 1);
}

void ScriptRunner::probe_tick() {
    if (!probe_.active || probe_.step.paused || last_tick_ <= probe_.wait_to) return;
    finish(Verdict::Fail, probe_.step.line, "headroom: no result by frame " + std::to_string(probe_.wait_to));
}

} // namespace nnh::tool::remote
