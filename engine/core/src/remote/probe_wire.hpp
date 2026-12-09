#pragma once
// The headroom probe's message and record (spec 038 FR-6; additive to D28's version 1). Pure: shared with tools/nnh.
// Tests: tests/remote/test_probe_wire.cpp.
//
// Message Probe (18), bytes 8–15: op u8 (1 Start, 2 Cancel), flags u8 (bit 0 strict), window u16 (10..600), grid u16
// (in 10 µs, 5..200), confirmations u8 (0..5), settle u8 (0..120); a Cancel has zeros there. Decoded into the 32-byte
// remote::Message's fields: op → screens, flags → stick, window → id, grid → slider, confirmations → press, settle →
// release.
// Record ProbeResult (16), 24 bytes: seq u16, state u8, flags u8 (bit 0 measured only, bit 1 losing), headroom u32 (µs),
// grid u32 (µs), confirmations u16, windows u16, frames u32, frame u32 (the game frame it ended or answered in). Sent only
// after a Probe message in this attachment.

#include <cstddef>
#include <cstdint>

#include "remote/remote_wire.hpp"

namespace nnh::detail::remote {

enum class ProbeOp : std::uint8_t { Start = 1, Cancel = 2 };
inline constexpr std::uint8_t kProbeStrict = 1u << 0;
inline constexpr std::uint16_t kProbeMinWindow = 10, kProbeMaxWindow = 600;
inline constexpr std::uint16_t kProbeMinGrid = 5, kProbeMaxGrid = 200; ///< in 10 µs
inline constexpr std::uint8_t kProbeMaxConfirmations = 5, kProbeMaxSettle = 120;

/// What a Start asks for (the engine's HeadroomDesc in wire units; max is always one slot's worth of the grid).
struct ProbeAsk {
    bool strict = false;
    std::uint16_t window = 60;
    std::uint16_t grid = 25; ///< 10 µs units: 0.25 ms
    std::uint8_t confirmations = 2;
    std::uint8_t settle = 10;
};

Message probe_start_message(const ProbeAsk& ask);
Message probe_cancel_message();
inline ProbeOp probe_op(const Message& m) { return static_cast<ProbeOp>(m.screens); }
ProbeAsk probe_ask(const Message& m);

/// For remote_wire.cpp: bytes 8–15 of a Probe message into `out`. False: Reject::Range.
bool decode_probe_arguments(const std::uint8_t* a, Message& out);
/// Bytes 8–15 (already zero) of a Probe message.
void encode_probe_arguments(const Message& m, std::uint8_t* a);

// ---- the record ---------------------------------------------------------------------------------------------

inline constexpr std::uint32_t kProbeResultPayload = 24;
inline constexpr std::uint8_t kProbeMeasuredOnly = 1u << 0;
inline constexpr std::uint8_t kProbeLosing = 1u << 1;

/// The states, as profile::HeadroomState: 0 Idle, 1 Running, 2 Done, 3 Inconclusive, 4 Cancelled.
struct ProbeRecord {
    std::uint16_t seq = 0;
    std::uint8_t state = 0;
    std::uint8_t flags = 0;
    std::uint32_t headroom_us = 0;
    std::uint32_t grid_us = 0;
    std::uint16_t confirmations = 0;
    std::uint16_t windows = 0;
    std::uint32_t frames = 0;
    std::uint32_t frame = 0;
};

/// Writes header + payload into `out` (kRecordHeaderSize + kProbeResultPayload bytes). @return the size written.
std::size_t encode_probe_result(const ProbeRecord& r, std::uint8_t* out);
/// Reads a payload (exactly kProbeResultPayload bytes). @return false for another length or a state above 4.
bool decode_probe_result(const std::uint8_t* payload, std::uint32_t length, ProbeRecord& out);

} // namespace nnh::detail::remote
