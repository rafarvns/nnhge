// Console remote session (see remote_internal.hpp): the PC's messages → schedule → remote input, and the
// records the console answers with. Fixed-size state (≈ 3.2 KB BSS, Debug/Development only), no heap.

#include "remote/remote_internal.hpp"

#include "app/dev_pause.hpp"

#include "log/engine_channels.hpp"
#include "nnh/build.hpp"
#include "nnh/platform/remote.hpp"
#include "nnh/platform/system.hpp"
#include "nnh/profile.hpp"
#include "remote/remote_input.hpp"
#include "remote/remote_reader.hpp"
#include "reload/reload_hooks.hpp"
#include "remote/remote_reload.hpp"
#include "reload/reload_wire.hpp"
#include "remote/remote_schedule.hpp"
#include "remote/remote_wire.hpp"
#include "system/system_internal.hpp"

namespace nnh::detail {

// remote_live.cpp (spec 030): live value and pause messages, the PC detaching, LiveState records.
void remote_live_message(const remote::Message& m, std::uint32_t frame);
void remote_live_detached();
void remote_probe_message(const remote::Message& m); // remote_probe.cpp (spec 038)
void remote_probe_detached();
void remote_send_live_state(std::uint32_t next_frame, std::uint8_t flags);

namespace {

using namespace remote;

/// Ticks go out on the Hello's frame and then every kTickEvery frames (plan 013, risks).
constexpr std::uint32_t kTickEvery = 4;
/// At most one "rejected" warning line per this many frames; the others are counted.
constexpr std::uint32_t kWarnEvery = 60;

struct Session {
    bool polling = true;    // the connection may exist; false after remote_receive() said -1
    bool attached = false;  // between Hello and Bye/off/disconnect: records may be sent
    bool quit = false;      // a Bye asked to quit
    bool exclusive = false; // a script owns the controls: the console's own input is ignored (Hello flag)
    bool check_rest = false; // a script just attached: warn about the console's controls not at rest
    bool off_logged = false;
    std::uint32_t next_tick = 0;
    bool warned = false;
    std::uint32_t last_warn = 0;
    int unreported = 0; // rejections since the last warning line
};

Session g_session;
RemoteReader g_reader;
RemoteSchedule g_schedule;
RemoteInput g_input;
std::uint8_t g_scratch[kScheduleCapacity * kMessageSize];
ReadItem g_items[kScheduleCapacity];

const char* reason_name(Reject reason) {
    switch (reason) {
    case Reject::None: break;
    case Reject::Magic: return "bad magic";
    case Reject::Type: return "unknown type";
    case Reject::Range: return "value out of range";
    case Reject::Order: return "frame out of order";
    case Reject::NotAttached: return "no Hello yet";
    case Reject::TooMany: return "remote input is off";
    }
    return "?";
}

/// Lets every remote control go and forgets what was waiting (Bye, off, disconnect).
void detach() {
    g_session.attached = false;
    g_session.exclusive = false;
    g_session.check_rest = false;
    g_schedule.clear();
    g_input.release_all();
    stereo_slider_override(-1.0f); // the console's own slider again
    set_language_override(nullptr); // and its own language (spec 029)
    screenshots_clear();
    remote_live_detached();
    remote_probe_detached();
    if (g_reload_session != nullptr) g_reload_session->detached(); // spec 031: a batch goes with the PC
}

/// The 3D slider (spec 026 FR-16): a value replaces the console's slider; `slider off` gives it back — to the script's
/// default 0 while a script owns the controls (spec 013 amendment), to the console's own otherwise.
void apply_slider(const Message& m) {
    if (m.slider != kSliderRelease) stereo_slider_override(static_cast<float>(m.slider) / static_cast<float>(kSliderMax));
    else stereo_slider_override(g_session.exclusive ? 0.0f : -1.0f);
}

/// The system language (spec 029 FR-27): a code replaces the console's language; `language off` gives it back — to the
/// script's default "en" while a script owns the controls, to the console's own otherwise.
void apply_language(const Message& m) {
    char code[kLanguageCodeBytes + 1];
    if (unpack_language(m, code)) set_language_override(code);
    else set_language_override(g_session.exclusive ? "en" : nullptr);
}

void warn_rejected(std::uint16_t seq, Reject reason, std::uint32_t frame) {
    if (g_session.warned && frame - g_session.last_warn < kWarnEvery) {
        ++g_session.unreported;
        return;
    }
    if (g_session.unreported > 0) {
        NNH_LOG_WARN(remote, "rejected message %u: %s (%d more since the last warning)", seq, reason_name(reason),
                     g_session.unreported);
    } else {
        NNH_LOG_WARN(remote, "rejected message %u: %s", seq, reason_name(reason));
    }
    g_session.warned = true;
    g_session.last_warn = frame;
    g_session.unreported = 0;
}

void attach(std::uint32_t frame, bool exclusive) {
    if (!g_session.attached) {
        NNH_LOG_INFO(remote, "PC attached: remote control on%s",
                     exclusive ? " (script: only its input counts)" : "");
    }
    g_session.attached = true;
    g_session.exclusive = exclusive;
    g_session.check_rest = exclusive;
    stereo_slider_override(exclusive ? 0.0f : -1.0f); // a script owns the slider too: 0 until it sets one
    set_language_override(exclusive ? "en" : nullptr); // and the language: "en" until it sets one (spec 029)
    std::uint8_t record[kMaxFixedRecord];
    send_record(record, encode_hello_record(frame, platform::capabilities(), build::flavor_name(), record));
    send_record(record, encode_tick_record(frame, record));
    g_session.next_tick = frame + kTickEvery;
}

void reject(const ReadItem& item, std::uint32_t frame) {
    std::uint8_t record[kMaxFixedRecord];
    send_record(record, encode_rejected_record(item.message.seq, item.reason, record));
    warn_rejected(item.message.seq, item.reason, frame);
    if (g_reader.off() && !g_session.off_logged) {
        g_session.off_logged = true;
        NNH_LOG_WARN(remote, "%d invalid messages in a row: remote input off until the PC reconnects",
                     kMaxBadInARow);
        detach();
    }
}

/// A game that links no reload kind answers reload messages as an older game does (spec 031, reload_hooks.hpp).
void no_reload(std::uint16_t seq) {
    std::uint8_t record[kMaxFixedRecord];
    send_record(record, encode_rejected_record(seq, Reject::Type, record));
}

/// The PC leaves (Bye): its controls go, and the game quits when asked to.
void leave(const Message& bye) {
    NNH_LOG_INFO(remote, "PC detached: remote control off");
    g_session.quit = g_session.quit || bye.quit;
    detach();
}

void accept(const Message& message, std::uint32_t frame) {
    if (message.type == MessageType::Hello) {
        attach(frame, message.exclusive);
    } else if (message.type == MessageType::Bye && message.quit) {
        leave(message); // a run that ended (FB-017): the game quits now, the input still queued for it is dropped
    } else if (is_reload_transfer(message.type)) { // spec 031: handled at receipt, never scheduled
        if (g_reload_session != nullptr) {
            g_reload_session->message(message, frame);
        } else if (message.type == MessageType::ReloadBegin || message.type == MessageType::ReloadNotice) {
            no_reload(message.seq); // nothing reloadable linked: `nnh` stops watching
        }
    } else if (!g_schedule.push(message, frame)) {
        std::uint8_t record[kMaxFixedRecord];
        send_record(record, encode_dropped_record(message.seq, record));
    }
}

/// Hands `got` bytes at `data` to the reader and what comes out to the session (payload pieces to the reload receiver).
void handle_bytes(const std::uint8_t* data, std::size_t got, std::uint32_t frame) {
    // A read yields at most `room` messages, plus payload pieces (spec 031): feed until every byte is handled.
    for (std::size_t at = 0; at < got;) {
        const FeedResult fed = g_reader.feed(data + at, got - at, frame, g_items, kScheduleCapacity);
        at += fed.consumed;
        for (std::size_t i = 0; i < fed.items; ++i) {
            if (g_items[i].payload_size > 0) {
                if (g_reload_session != nullptr) g_reload_session->payload(g_items[i].payload, g_items[i].payload_size, frame);
            } else if (g_items[i].reason == Reject::None) {
                accept(g_items[i].message, frame);
            } else {
                reject(g_items[i], frame);
            }
        }
    }
}

/// Reads what arrived (bounded by the queue's room, at least one message so a full queue answers Dropped). While a
/// reload batch arrives (spec 031), more reads follow in the same frame up to kReloadReadPerFrame bytes, a chunk's bytes
/// read in place into the reload receive buffer. @return false when the connection is gone.
bool read_messages(std::uint32_t frame) {
    NNH_PROFILE_SCOPE("remote"); // the per-frame poll's cost (a socket call on the console), in the overlay
    std::size_t budget = kReloadReadPerFrame;
    for (int round = 0; round < 64; ++round) {
        std::uint8_t* into = g_scratch;
        std::size_t wanted = 0;
        const bool payload = g_reader.payload_left() > 0;
        if (payload) {
            std::size_t room = 0;
            std::uint8_t* window = g_reload_session != nullptr ? g_reload_session->window(room) : nullptr;
            if (window != nullptr && room > 0) into = window;
            else room = sizeof g_scratch;
            wanted = g_reader.payload_left();
            if (wanted > room) wanted = room;
            if (wanted > budget) wanted = budget;
        } else {
            const std::size_t room = g_schedule.room() > 0 ? g_schedule.room() : 1;
            wanted = g_reader.bytes_wanted(room);
            if (wanted > sizeof g_scratch) wanted = sizeof g_scratch;
            if (round > 0 && wanted > budget) wanted = budget;
        }
        if (wanted == 0) break;
        const long got = platform::remote_receive(into, wanted);
        if (got < 0) return false;
        handle_bytes(into, static_cast<std::size_t>(got), frame);
        if (round > 0 || payload) budget -= static_cast<std::size_t>(got) < budget ? static_cast<std::size_t>(got) : budget;
        // Idle: one read, as before spec 031. Go on only while a batch's bytes keep coming.
        if (static_cast<std::size_t>(got) < wanted || budget == 0) break;
        if (!payload && g_reader.payload_left() == 0) break;
    }
    if (g_reload_session != nullptr) g_reload_session->flush();
    return true;
}

/// @return how many messages were applied.
int apply_due(std::uint32_t frame) {
    Message message;
    int applied = 0;
    while (g_schedule.pop_due(frame, message)) {
        ++applied;
        if (is_late(message, frame) && message.type != MessageType::Bye) { // leaving has no timing (FB-017)
            std::uint8_t record[kMaxFixedRecord];
            send_record(record, encode_late_record(message.seq, message.frame, frame, record));
        }
        switch (message.type) {
        case MessageType::Screenshot: screenshots_request(message.id, message.screens, frame); break;
        case MessageType::Slider: apply_slider(message); break;
        case MessageType::Language: apply_language(message); break;
        case MessageType::LiveSet:
        case MessageType::Live:
        case MessageType::Pause: remote_live_message(message, frame); break;
        case MessageType::Probe: remote_probe_message(message); break;
        case MessageType::ReloadApply:
            if (g_reload_session != nullptr) g_reload_session->apply(message, frame);
            else no_reload(message.seq);
            break;
        case MessageType::Bye: // without quit (an interactive `end`, --keep-open): after what was queued before it
            leave(message);
            return applied; // nothing after a Bye was queued by this connection
        default: g_input.apply(message); break;
        }
    }
    return applied;
}

/// The console's own controls a script hides, said once when it attaches (a resting Circle Pad past the dead
/// zone, like some Old 3DS pads, would otherwise have moved things: spec 013 amendment 2026-11-24).
void warn_not_at_rest(const platform::InputSample& physical) {
    const RestReport r = rest_report(physical);
    constexpr const char* kIgnored = "ignored while the script runs";
    if (r.circle_moved) {
        NNH_LOG_WARN(remote, "Circle Pad not at rest (%.3f, %.3f): %s", static_cast<double>(physical.circle_x),
                     static_cast<double>(physical.circle_y), kIgnored);
    }
    if (r.cstick_moved) {
        NNH_LOG_WARN(remote, "C-Stick not at rest (%.3f, %.3f): %s", static_cast<double>(physical.cstick_x),
                     static_cast<double>(physical.cstick_y), kIgnored);
    }
    if (r.buttons != 0) NNH_LOG_WARN(remote, "buttons held (0x%04X): %s", static_cast<unsigned>(r.buttons), kIgnored);
    if (r.touching) NNH_LOG_WARN(remote, "screen touched (%d, %d): %s", physical.touch_x, physical.touch_y, kIgnored);
}

void disconnected() {
    g_session.polling = false;
    if (g_session.attached) NNH_LOG_INFO(remote, "PC disconnected: remote controls released");
    detach();
}

} // namespace

bool remote::session_attached() { return g_session.attached; }

void remote::send_record(const std::uint8_t* bytes, std::size_t size) {
    if (g_session.attached) platform::remote_send(bytes, size);
}

bool remote_frame_start(std::uint64_t frame_number, platform::InputSample& sample) {
    const auto frame = static_cast<std::uint32_t>(frame_number);
    if (g_session.polling) {
        if (!read_messages(frame)) {
            disconnected();
        } else {
            // A paused tick (spec 030 D52) that applied messages tells the PC: its frames don't move meanwhile.
            if (apply_due(frame) > 0 && g_session.attached && dev_pause_state().paused()) remote_send_live_state(frame, 0);
            if (g_session.attached && frame >= g_session.next_tick) {
                std::uint8_t record[kMaxFixedRecord];
                send_record(record, encode_tick_record(frame, record));
                g_session.next_tick = frame + kTickEvery;
            }
        }
    }
    if (g_session.check_rest) {
        g_session.check_rest = false;
        warn_not_at_rest(sample);
    }
    if (g_session.exclusive) g_input.replace_into(sample);
    else g_input.merge_into(sample);
    return !g_session.quit;
}

void remote_frame_ended(std::uint64_t frame) {
    if (g_session.attached) screenshots_send(static_cast<std::uint32_t>(frame));
}

void remote_reset() {
    stereo_slider_override(-1.0f);
    set_language_override(nullptr);
    g_session = Session{};
    g_reader.reset();
    g_schedule.clear();
    g_input.release_all();
    screenshots_clear();
}

void remote_shutdown() { screenshots_clear(); }

} // namespace nnh::detail
