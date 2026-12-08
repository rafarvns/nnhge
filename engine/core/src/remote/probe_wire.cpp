// The headroom probe's message and record (see probe_wire.hpp). Pure: only the standard library and the wire header.

#include "remote/probe_wire.hpp"

namespace nnh::detail::remote {
namespace {

std::uint16_t get16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t get32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
void put16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}
void put32(std::uint8_t* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>(v >> (8 * i));
}

} // namespace

Message probe_start_message(const ProbeAsk& ask) {
    Message m;
    m.type = MessageType::Probe;
    m.screens = static_cast<std::uint8_t>(ProbeOp::Start);
    m.stick = ask.strict ? kProbeStrict : 0;
    m.id = ask.window;
    m.slider = ask.grid;
    m.press = ask.confirmations;
    m.release = ask.settle;
    return m;
}

Message probe_cancel_message() {
    Message m;
    m.type = MessageType::Probe;
    m.screens = static_cast<std::uint8_t>(ProbeOp::Cancel);
    return m;
}

ProbeAsk probe_ask(const Message& m) {
    return ProbeAsk{.strict = (m.stick & kProbeStrict) != 0,
                    .window = m.id,
                    .grid = m.slider,
                    .confirmations = static_cast<std::uint8_t>(m.press),
                    .settle = static_cast<std::uint8_t>(m.release)};
}

bool decode_probe_arguments(const std::uint8_t* a, Message& out) {
    out.screens = a[0];
    out.stick = a[1];
    out.id = get16(a + 2);
    out.slider = get16(a + 4);
    out.press = a[6];
    out.release = a[7];
    if (a[0] == static_cast<std::uint8_t>(ProbeOp::Cancel)) {
        for (int i = 1; i < 8; ++i)
            if (a[i] != 0) return false;
        return true;
    }
    return a[0] == static_cast<std::uint8_t>(ProbeOp::Start) && (a[1] & ~kProbeStrict) == 0 &&
           out.id >= kProbeMinWindow && out.id <= kProbeMaxWindow && out.slider >= kProbeMinGrid &&
           out.slider <= kProbeMaxGrid && a[6] <= kProbeMaxConfirmations && a[7] <= kProbeMaxSettle;
}

void encode_probe_arguments(const Message& m, std::uint8_t* a) {
    a[0] = m.screens;
    a[1] = m.stick;
    put16(a + 2, m.id);
    put16(a + 4, m.slider);
    a[6] = static_cast<std::uint8_t>(m.press);
    a[7] = static_cast<std::uint8_t>(m.release);
}

std::size_t encode_probe_result(const ProbeRecord& r, std::uint8_t* out) {
    encode_record_header(RecordType::ProbeResult, kProbeResultPayload, out);
    std::uint8_t* p = out + kRecordHeaderSize;
    put16(p, r.seq);
    p[2] = r.state;
    p[3] = r.flags;
    put32(p + 4, r.headroom_us);
    put32(p + 8, r.grid_us);
    put16(p + 12, r.confirmations);
    put16(p + 14, r.windows);
    put32(p + 16, r.frames);
    put32(p + 20, r.frame);
    return kRecordHeaderSize + kProbeResultPayload;
}

bool decode_probe_result(const std::uint8_t* p, std::uint32_t length, ProbeRecord& out) {
    if (length != kProbeResultPayload || p[2] > 4 || (p[3] & ~(kProbeMeasuredOnly | kProbeLosing)) != 0) return false;
    out.seq = get16(p);
    out.state = p[2];
    out.flags = p[3];
    out.headroom_us = get32(p + 4);
    out.grid_us = get32(p + 8);
    out.confirmations = get16(p + 12);
    out.windows = get16(p + 14);
    out.frames = get32(p + 16);
    out.frame = get32(p + 20);
    return true;
}

} // namespace nnh::detail::remote
