// Probe messages over the session (spec 038 T4.5, FR-6): a Start begins a headroom probe and its end sends one
// ProbeResult; no record without a Probe message; a Cancel; a Start while one runs is answered with Running.

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/profile.hpp"
#include "remote/probe_wire.hpp"
#include "remote_fixture.hpp"

using namespace remote_test;
using nnh::profile::HeadroomState;

namespace {

void restart_attached() {
    nnh::shutdown();
    fake::reset();
    fake::set_time_step_per_read(10'000);
    CHECK(nnh::init({}));
    fake::remote_connect();
    send(hello());
    CHECK(nnh::frame()); // frame 1: attached
}

wire::Message stamped(wire::Message m, std::uint16_t seq) {
    m.seq = seq;
    return m;
}

/// A quick probe: windows of 10, grid 1 ms, one confirmation, settle 1.
wire::Message quick_start(std::uint16_t seq) {
    return stamped(wire::probe_start_message({.window = 10, .grid = 100, .confirmations = 1, .settle = 1}), seq);
}

bool result_record(wire::ProbeRecord& out, int nth = 0) {
    const Sent s = sent();
    const Record* r = s.find(wire::RecordType::ProbeResult, nth);
    return r != nullptr && wire::decode_probe_result(r->payload, r->length, out);
}

} // namespace

NNH_TEST(remote_probe_message_starts_probe_record_sent) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart_attached();
    fake::remote_clear_sent();
    send(quick_start(5));
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Running);
    wire::ProbeRecord r;
    CHECK(!result_record(r)); // nothing until it ends
    for (int i = 0; i < 400 && nnh::profile::headroom_result().state == HeadroomState::Running; ++i) {
        fake::advance_time(nnh::Duration::from_ms(10));
        CHECK(nnh::frame());
    }
    CHECK(sent().count_of(wire::RecordType::ProbeResult) == 1);
    CHECK(result_record(r));
    CHECK(r.seq == 5);
    CHECK(r.state == static_cast<std::uint8_t>(HeadroomState::Done));
    CHECK(r.headroom_us >= 14'000 && r.headroom_us <= 15'000); // 10 ms of game, the session's clock reads
    CHECK(r.grid_us == 1'000);
    CHECK((r.flags & wire::kProbeMeasuredOnly) != 0);
    CHECK(r.frame == nnh::frame_count());
    CHECK(nnh::frame());
    CHECK(sent().count_of(wire::RecordType::ProbeResult) == 1); // once
    nnh::shutdown();
}

NNH_TEST(remote_probe_no_record_without_message) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart_attached();
    fake::remote_clear_sent();
    CHECK(nnh::profile::headroom_start({.window = 10, .settle = 0, .grid = nnh::Duration::from_ms(2),
                                        .confirmations = 0})); // the game's own probe
    for (int i = 0; i < 200 && nnh::profile::headroom_result().state == HeadroomState::Running; ++i) {
        fake::advance_time(nnh::Duration::from_ms(10));
        CHECK(nnh::frame());
    }
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Done);
    CHECK(sent().count_of(wire::RecordType::ProbeResult) == 0);
    nnh::shutdown();
}

NNH_TEST(remote_probe_cancel_message) {
    if constexpr (!nnh::build::kDevToolsEnabled) return;
    restart_attached();
    send(quick_start(2));
    CHECK(nnh::frame());
    fake::remote_clear_sent();
    send(quick_start(3)); // one runs: answered with Running, nothing restarted
    CHECK(nnh::frame());
    wire::ProbeRecord r;
    CHECK(result_record(r) && r.seq == 3 && r.state == static_cast<std::uint8_t>(HeadroomState::Running));
    fake::remote_clear_sent();
    send(stamped(wire::probe_cancel_message(), 4));
    CHECK(nnh::frame());
    CHECK(nnh::profile::headroom_result().state == HeadroomState::Cancelled);
    CHECK(sent().count_of(wire::RecordType::ProbeResult) == 1);
    CHECK(result_record(r) && r.seq == 4 && r.state == static_cast<std::uint8_t>(HeadroomState::Cancelled));
    fake::remote_clear_sent();
    send(stamped(wire::probe_cancel_message(), 5)); // nothing runs: the last state again
    CHECK(nnh::frame());
    CHECK(result_record(r) && r.seq == 5 && r.state == static_cast<std::uint8_t>(HeadroomState::Cancelled));
    nnh::shutdown();
}
