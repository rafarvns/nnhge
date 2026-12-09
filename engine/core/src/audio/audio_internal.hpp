#pragma once
// The audio module for the frame loop and the other audio files. Internal.

#include <cstddef>
#include <cstdint>

#include "assets/asset_path.hpp"
#include "audio/mix.hpp"
#include "audio/voice_table.hpp"
#include "nnh/app.hpp"
#include "nnh/assets.hpp"
#include "nnh/audio.hpp"
#include "nnh/memory.hpp"
#include "nnh/platform/audio.hpp"
#include "nnh/time.hpp"

namespace nnh {

/// Reaches into nnh::Sound for the engine (friend of Sound).
struct SoundAccess {
    static int slot(const Sound& s) { return s.slot_; }
    static std::uint32_t generation(const Sound& s) { return s.generation_; }
    static Sound make(int slot, std::uint32_t generation) {
        Sound s;
        s.slot_ = slot;
        s.generation_ = generation;
        return s;
    }
};

namespace detail {

/// Decoded sounds are limited to this many bytes (longer audio is music, streamed): the public constant.
inline constexpr std::size_t kMaxSoundBytes = nnh::kMaxSoundBytes;
/// The 3DS DSP has 24 channels; 2 are kept for music.
inline constexpr int kMaxVoices = 22;

struct SoundSlot {
    bool active = false;
    std::uint32_t generation = 0;
    platform::SampleHandle sample = 0; ///< 0 when audio is unavailable
    std::uint32_t frames = 0;
    int channels = 0;
    std::uint32_t rate = 0;
    std::size_t bytes = 0;
    bool drop_logged = false;
    const std::int16_t* pcm = nullptr; ///< the sample's frames (music from memory, spec 035); null without output
    std::uint32_t loop_start = 0;      ///< the Ogg file's LOOPSTART tag (0: none)
};

/// Music's part of the frame loop (music.cpp). Registered the first time a game uses music::, so a game
/// without music doesn't link the decoders (stb_vorbis is ~60 KB on the 3DS).
struct MusicHooks {
    void (*frame)(Duration delta);
    void (*shutdown)();
    void (*mix_changed)(); ///< group volume or pause changed: re-send the streams' gains and pause
    void (*sound_gone)(int slot);     ///< a Sound is reset: its music from memory stops (no event; spec 035)
    void (*sound_reloaded)(int slot); ///< a Sound's samples were swapped (spec 031): its music goes on in them
};

/// The spec 035 mixer step (mix_frame.cpp): voice fades, duck rules and envelopes, re-sends. Registered the first time
/// a game ducks, fades or uses a SoundChannel, so a game that never does links none of it (FR-12).
struct MixHooks {
    void (*frame)(); ///< steps 2 to 5 of audio_frame (plan 035, "Behaviour, frame by frame")
    void (*reset)(); ///< init/shutdown: every duck and rule forgotten
};

/// Registers the mixer step (mix_frame.cpp); duck_api, voice_fade and channel call it on first use.
void mixing_register();

/// Re-sends a voice's gains and rate to the platform (voice_api.cpp).
void send_voice_params(int index);

/// Fades a voice out and ends it without SoundFinished (voice_fade.cpp; a SoundChannel's cut fade).
void voice_fade_out_quietly(Voice voice, float seconds);

struct AudioState {
    bool ready = false;
    bool available = false; ///< the platform has audio output
    VoiceTable voices;
    VoiceState* voice_storage = nullptr;
    SoundSlot* sounds = nullptr;
    int max_sounds = 0;
    Mixer mixer;
    const MusicHooks* music = nullptr; ///< set by music.cpp on first use
    const MixHooks* mixing = nullptr;  ///< set by mixing_register() on first use (spec 035)
};

AudioState& audio_state();
MemTag& audio_memory_tag();

/// nnh::init(): tables from `config`, then the platform's output (its absence is logged, not an error).
/// @return false only if the tables can't be allocated.
bool audio_init(const AudioConfig& config);
void audio_shutdown();

/// Once per frame, before events are dispatched: ends finished voices and publishes SoundFinished.
void audio_frame(Duration delta);

/// The asset of a sound or track `path` given without extension: path.wav, else path.ogg (written to
/// `out`). @return true for Ogg. Errors (logged): InvalidArgument, NotFound.
Result<bool> find_audio_asset(const char* path, char (&out)[kMaxAssetPath + 1]);


/// Decodes a WAV or Ogg Vorbis file into `out` (a platform sample when there is audio output). Errors are logged.
Result<void> decode_sound(const char* path, const AssetData& file, bool ogg, SoundSlot& out);
/// Hot reload (spec 031, sound_reload.cpp; Debug/Development): load_sound() made slot `slot` from `asset_path`.
void sound_reload_loaded(int slot, std::uint32_t generation, const char* asset_path);

/// Hot reload of music (spec 031; Debug/Development): music.cpp opened stream slot `slot` from `asset_path`
/// (music_reload.cpp keeps the path's hash); the reload's commit reopens it (music.cpp); what a prepare checks.
void music_reload_opened(int slot, const char* asset_path);
void music_reload_reopen(int slot, const char* asset_path);
bool music_reload_active(int slot);
std::uint64_t music_reload_loop_option(int slot);
bool music_reload_loops(int slot);

/// The live sound behind a handle, or nullptr.
SoundSlot* sound_get(int slot, std::uint32_t generation);

/// Calls `fn(index)` for every active voice.
template <typename Fn>
void for_each_voice(Fn&& fn) {
    AudioState& a = audio_state();
    for (int i = 0; i < a.voices.count(); ++i) {
        if (a.voices.at(i).active) fn(i);
    }
}

/// Stops a voice on the platform (if any) and frees it, without an event.
void end_voice(int index);

/// Stops (without an event) every voice playing a sound slot.
void stop_voices_of(int sound_slot);

/// The platform sample of a Sound (0 if none); for tests.
platform::SampleHandle sound_sample(const Sound& sound);

} // namespace detail
} // namespace nnh
