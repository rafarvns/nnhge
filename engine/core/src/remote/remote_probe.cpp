// The session's Probe messages (spec 038 FR-6): a Start begins a headroom probe (or is answered at once with the running
// one's state), a Cancel ends it; the probe's end sends a ProbeResult record while this attachment lasts. Debug/
// Development only (remote_session.cpp's apply_due). Tests: tests/remote/test_remote_probe.cpp.

#include "measure/headroom_run.hpp"
#include "nnh/app.hpp"
#include "nnh/profile.hpp"
#include "remote/probe_wire.hpp"
#include "remote/remote_internal.hpp"

namespace nnh::detail {
namespace {

std::uint16_t g_seq = 0; // the Probe message the next record answers

void send_result(const profile::HeadroomResult& r) {
    remote::ProbeRecord rec;
    rec.seq = g_seq;
    rec.state = static_cast<std::uint8_t>(r.state);
    rec.flags = static_cast<std::uint8_t>((r.verdict == profile::Verdict::MeasuredOnly ? remote::kProbeMeasuredOnly : 0) |
                                          (r.losing ? remote::kProbeLosing : 0));
    rec.headroom_us = static_cast<std::uint32_t>(r.headroom.ns / 1000);
    rec.grid_us = static_cast<std::uint32_t>(r.grid.ns / 1000);
    rec.confirmations = static_cast<std::uint16_t>(r.confirmations);
    rec.windows = static_cast<std::uint16_t>(r.windows);
    rec.frames = static_cast<std::uint32_t>(r.frames);
    rec.frame = static_cast<std::uint32_t>(frame_count() + 1); // the frame starting (its present point or messages)
    std::uint8_t out[remote::kRecordHeaderSize + remote::kProbeResultPayload];
    remote::send_record(out, remote::encode_probe_result(rec, out));
}

void finished(const profile::HeadroomResult& r) {
    g_probe_finished = nullptr;
    send_result(r);
}

} // namespace

void remote_probe_message(const remote::Message& m) {
    g_seq = m.seq;
    if (remote::probe_op(m) == remote::ProbeOp::Cancel) {
        if (probe_running()) {
            g_probe_finished = &finished;
            profile::headroom_cancel(); // its record follows from the end
        } else {
            send_result(profile::headroom_result());
        }
        return;
    }
    if (probe_running()) { // refused: the record says it runs
        send_result(profile::headroom_result());
        return;
    }
    const remote::ProbeAsk ask = remote::probe_ask(m);
    profile::HeadroomDesc desc;
    desc.window = ask.window;
    desc.settle = ask.settle;
    desc.grid = Duration{static_cast<std::int64_t>(ask.grid) * 10'000};
    desc.max = Duration{profile::kDisplaySlot.ns / desc.grid.ns * desc.grid.ns}; // whole steps up to one slot
    desc.confirmations = ask.confirmations;
    desc.strict = ask.strict;
    if (!profile::headroom_start(desc)) {
        send_result(profile::headroom_result());
        return;
    }
    g_probe_finished = &finished;
}

void remote_probe_detached() { g_probe_finished = nullptr; } // a probe goes on; its line stays in the log

} // namespace nnh::detail
