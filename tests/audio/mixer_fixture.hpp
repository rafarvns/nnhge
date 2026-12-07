#pragma once
// Shared setup for the spec 035 mixer tests (ducks, fades, channels, position, music from memory): an engine on the
// fake platform with or without audio output, a few sounds and tracks, and frame helpers at 60 Hz. The AC bodies are
// functions taking `output` so test_audio_misuse.cpp runs them again without audio output (AC-8).

#include <cmath>
#include <cstdint>
#include <utility>

#include "audio_test_util.hpp"
#include "nnh/audio.hpp"
#include "nnh/events.hpp"
#include "nnh/platform_fake.hpp"
#include "test.hpp"

namespace mixer_test {

namespace fake = nnh::platform_fake;

/// 16 kHz mono sounds: `beep` 0.5 s (8000 frames), `line` 1 s (16000 frames, value = frame index & 0x7FFF).
inline std::uint8_t g_beep[64 + 8000 * 2];
inline std::uint8_t g_line[64 + 16000 * 2];
/// Two 8 kHz mono tracks of 10000 frames (1.25 s): `a` counts up, `b` down.
inline std::uint8_t g_track_a[64 + 10000 * 2];
inline std::uint8_t g_track_b[64 + 10000 * 2];
inline constexpr char kIndex[] = "sfx/beep.wav\nsfx/line.wav\nmusic/a.wav\nmusic/b.wav\n";

struct Sounds {
    nnh::Sound beep;
    nnh::Sound line;
};

inline nnh::Sound load(const char* path) {
    auto s = nnh::load_sound(path);
    CHECK(s.ok());
    return s ? std::move(s.value()) : nnh::Sound{};
}

/// A fresh engine (audio output or not) with the assets above.
inline Sounds start(bool output = true, nnh::AppConfig config = {}) {
    nnh::shutdown();
    fake::reset();
    fake::set_audio_available(output);
    const std::size_t beep = audio_test::make_wav(g_beep, 1, 16, 16000, 8000, [](std::uint32_t i) { return int(i & 0x7FFF); });
    const std::size_t line = audio_test::make_wav(g_line, 1, 16, 16000, 16000, [](std::uint32_t i) { return int(i & 0x7FFF); });
    const std::size_t a = audio_test::make_wav(g_track_a, 1, 16, 8000, 10000, [](std::uint32_t i) { return int(i); });
    const std::size_t b = audio_test::make_wav(g_track_b, 1, 16, 8000, 10000, [](std::uint32_t i) { return -int(i); });
    fake::add_asset(".nnh_assets", kIndex, sizeof kIndex - 1);
    fake::add_asset("sfx/beep.wav", g_beep, beep);
    fake::add_asset("sfx/line.wav", g_line, line);
    fake::add_asset("music/a.wav", g_track_a, a);
    fake::add_asset("music/b.wav", g_track_b, b);
    CHECK(nnh::init(config));
    Sounds sounds{load("sfx/beep"), load("sfx/line")};
    fake::advance_time(nnh::Duration{16'666'667});
    CHECK(nnh::frame()); // the clock's first frame has no delta: from here on every frame() is 1/60 s
    return sounds;
}

/// One nnh::frame() of 1/60 s.
inline void frame() {
    fake::advance_time(nnh::Duration{16'666'667});
    CHECK(nnh::frame());
}

inline void frames(int n) {
    for (int i = 0; i < n; ++i) frame();
}

/// A whole number of 60 Hz frames, in seconds (the API's unit; Q7 rounds back to the same count).
inline float secs(int frames) { return static_cast<float>(frames) / 60.0f; }

inline bool near(float a, float b, float tolerance = 1e-5f) { return std::fabs(a - b) < tolerance; }

inline const fake::FakeVoice& platform_voice(nnh::Voice v) { return fake::state().voices[v.index]; }

/// Ends a voice: with output the platform says it played its last frame; without, its clock runs out.
inline void finish(nnh::Voice v, bool output) {
    if (output) {
        fake::finish_voice(v.index);
        frame();
    } else {
        frames(61); // every test sound is at most 1 s
    }
}

} // namespace mixer_test
