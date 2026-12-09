// The probe's message and record (spec 038 T4.4, FR-6): round trips through the 16-byte message, ranges, the record.

#include <cstring>

#include "remote/probe_wire.hpp"
#include "test.hpp"

namespace wire = nnh::detail::remote;

namespace {

bool round_trip(const wire::Message& m, wire::Message& out) {
    std::uint8_t bytes[wire::kMessageSize];
    wire::encode_message(m, bytes);
    if (wire::decode_message(bytes, out) != wire::Reject::None) return false;
    std::uint8_t again[wire::kMessageSize];
    wire::encode_message(out, again);
    return std::memcmp(bytes, again, sizeof bytes) == 0;
}

wire::Reject decode_with(std::uint8_t index, std::uint8_t value) {
    std::uint8_t bytes[wire::kMessageSize];
    wire::encode_message(wire::probe_start_message({}), bytes);
    bytes[index] = value;
    wire::Message out;
    return wire::decode_message(bytes, out);
}

} // namespace

NNH_TEST(probe_message_round_trip) {
    wire::Message out;
    const wire::ProbeAsk ask{.strict = true, .window = 120, .grid = 10, .confirmations = 3, .settle = 0};
    CHECK(round_trip(wire::probe_start_message(ask), out));
    CHECK(out.type == wire::MessageType::Probe);
    CHECK(wire::probe_op(out) == wire::ProbeOp::Start);
    const wire::ProbeAsk back = wire::probe_ask(out);
    CHECK(back.strict && back.window == 120 && back.grid == 10 && back.confirmations == 3 && back.settle == 0);
    CHECK(round_trip(wire::probe_cancel_message(), out));
    CHECK(wire::probe_op(out) == wire::ProbeOp::Cancel);
    const wire::ProbeAsk defaults = wire::probe_ask([] {
        wire::Message m;
        CHECK(round_trip(wire::probe_start_message({}), m));
        return m;
    }());
    CHECK(!defaults.strict && defaults.window == 60 && defaults.grid == 25 && defaults.confirmations == 2 &&
          defaults.settle == 10);
}

NNH_TEST(probe_out_of_range_rejected) {
    CHECK(decode_with(8, 0) == wire::Reject::Range);   // op
    CHECK(decode_with(8, 3) == wire::Reject::Range);
    CHECK(decode_with(9, 2) == wire::Reject::Range);   // an unknown flag
    CHECK(decode_with(10, 9) == wire::Reject::Range);  // window 9 (low byte; high 0)
    CHECK(decode_with(11, 3) == wire::Reject::Range);  // window ≥ 768
    CHECK(decode_with(12, 4) == wire::Reject::Range);  // grid 40 µs
    CHECK(decode_with(12, 201) == wire::Reject::Range); // grid 2.01 ms
    CHECK(decode_with(14, 6) == wire::Reject::Range);  // confirmations
    CHECK(decode_with(15, 121) == wire::Reject::Range); // settle
    CHECK(decode_with(10, 10) == wire::Reject::None);
    CHECK(decode_with(12, 200) == wire::Reject::None);
    std::uint8_t cancel[wire::kMessageSize];
    wire::encode_message(wire::probe_cancel_message(), cancel);
    cancel[10] = 1; // a Cancel carries nothing
    wire::Message out;
    CHECK(wire::decode_message(cancel, out) == wire::Reject::Range);
}

NNH_TEST(probe_result_record_round_trip) {
    const wire::ProbeRecord r{.seq = 7, .state = 2, .flags = wire::kProbeMeasuredOnly, .headroom_us = 3250,
                              .grid_us = 250, .confirmations = 2, .windows = 9, .frames = 640, .frame = 123456};
    std::uint8_t out[wire::kRecordHeaderSize + wire::kProbeResultPayload];
    CHECK(wire::encode_probe_result(r, out) == sizeof out);
    wire::RecordHeader h;
    CHECK(wire::decode_record_header(out, h));
    CHECK(h.type == wire::RecordType::ProbeResult && h.length == wire::kProbeResultPayload);
    wire::ProbeRecord back;
    CHECK(wire::decode_probe_result(out + wire::kRecordHeaderSize, h.length, back));
    CHECK(back.seq == 7 && back.state == 2 && back.flags == wire::kProbeMeasuredOnly && back.headroom_us == 3250 &&
          back.grid_us == 250 && back.confirmations == 2 && back.windows == 9 && back.frames == 640 &&
          back.frame == 123456);
}

NNH_TEST(probe_record_length_exact) {
    std::uint8_t out[wire::kRecordHeaderSize + wire::kProbeResultPayload];
    wire::encode_probe_result({}, out);
    wire::ProbeRecord back;
    CHECK(!wire::decode_probe_result(out + wire::kRecordHeaderSize, wire::kProbeResultPayload - 1, back));
    CHECK(!wire::decode_probe_result(out + wire::kRecordHeaderSize, wire::kProbeResultPayload + 1, back));
    out[wire::kRecordHeaderSize + 2] = 5; // no such state
    CHECK(!wire::decode_probe_result(out + wire::kRecordHeaderSize, wire::kProbeResultPayload, back));
    // A header announcing another length for the type is refused.
    std::uint8_t header[wire::kRecordHeaderSize];
    wire::encode_record_header(wire::RecordType::ProbeResult, wire::kProbeResultPayload + 1, header);
    wire::RecordHeader h;
    CHECK(!wire::decode_record_header(header, h));
}
