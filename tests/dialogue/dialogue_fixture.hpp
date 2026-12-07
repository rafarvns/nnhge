#pragma once
// The dialogue tests' engine (spec 036): the fake platform with or without audio output, two voice clips (90 and 30
// frames at 16 kHz), frame helpers at 60 Hz, and a queue made with test settings.

#include <cstdint>
#include <utility>

#include "../audio/audio_test_util.hpp"
#include "nnh/app.hpp"
#include "nnh/audio.hpp"
#include "nnh/dialogue.hpp"
#include "nnh/events.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace dialogue_test {

namespace fake = nnh::platform_fake;

inline std::uint8_t g_ninety[64 + 24000 * 2]; ///< 1.5 s at 16 kHz: 90 frames
inline std::uint8_t g_thirty[64 + 8000 * 2];  ///< 0.5 s: 30 frames
inline constexpr char kIndex[] = "voice/ninety.wav\nvoice/thirty.wav\n";

struct Voices {
    nnh::Sound ninety;
    nnh::Sound thirty;
};

inline nnh::Sound load(const char* path) {
    auto s = nnh::load_sound(path);
    CHECK(s.ok());
    return s ? std::move(s.value()) : nnh::Sound{};
}

/// A fresh engine (audio output or not) with the two clips loaded.
inline Voices start(bool output = true) {
    nnh::shutdown();
    fake::reset();
    fake::set_audio_available(output);
    const std::size_t a = audio_test::make_wav(g_ninety, 1, 16, 16000, 24000, [](std::uint32_t i) { return int(i & 0x3FFF); });
    const std::size_t b = audio_test::make_wav(g_thirty, 1, 16, 16000, 8000, [](std::uint32_t i) { return int(i & 0x3FFF); });
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("voice/ninety.wav", g_ninety, a);
    fake::add_asset("voice/thirty.wav", g_thirty, b);
    CHECK(nnh::init());
    Voices v{load("voice/ninety"), load("voice/thirty")};
    fake::advance_time(nnh::Duration{16'666'667});
    CHECK(nnh::frame());
    return v;
}

/// One nnh::frame() of 1/60 s.
inline void frame() {
    fake::advance_time(nnh::Duration{16'666'667});
    CHECK(nnh::frame());
}

/// Simple settings: base 60 frames, no per-character time, no minimum, tail 20, breath 10, whole 10 before the end.
inline nnh::DialogueDesc simple(nnh::DialogueDesc d = {}) {
    d.base = nnh::Frames{60};
    d.per_char = nnh::Frames{0};
    d.min_text = nnh::Frames{0};
    d.tail = nnh::Frames{20};
    d.breath = nnh::Frames{10};
    d.reveal_lead = nnh::Frames{10};
    return d;
}

inline nnh::DialogueQueue make(const nnh::DialogueDesc& d) {
    auto q = nnh::DialogueQueue::create(d);
    CHECK(q.ok());
    return q ? std::move(q.value()) : nnh::DialogueQueue{};
}

/// Updates `q` `n` times.
inline void updates(nnh::DialogueQueue& q, int n) {
    for (int i = 0; i < n; ++i) q.update();
}

} // namespace dialogue_test
