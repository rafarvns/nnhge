#pragma once
/// @file nnh/audio.hpp
/// Sound effects and the mixer (spec 008). Sounds are WAV or Ogg Vorbis files in the game's assets,
/// loaded by path; each play() is a voice with its own volume, pan and pitch. See docs/api/audio.md.
///
/// @code
/// auto jump = nnh::load_sound("sfx/jump");          // assets/sfx/jump.wav (or .ogg)
/// if (!jump) { NNH_LOG_ERROR(game, "%s", jump.error().message); return; }
/// nnh::Sound sound = std::move(jump.value());
/// nnh::audio::play(sound, {.volume = 0.8f, .pan = -0.5f});
/// @endcode
///
/// Experimental in 1.x (docs/api/stability.md): spec 035's additions — the Interface group, ducks and duck rules,
/// voice fades and position, SoundChannel, music from memory, sound_info/SoundInfo/kMaxSoundBytes; and
/// music::Options::preload and music::stream_stats() (D74). The rest is stable.

#include <cstddef>
#include <cstdint>

#include "nnh/result.hpp"

namespace nnh {

/// Mixer groups: each sound plays in one; the final volume is voice × group × duck × master.
/// Interface (spec 035, experimental) is for menu and HUD sounds: pause the effects, keep the clicks.
enum class AudioGroup : std::uint8_t { Effects, Music, Dialogue, Interface };
inline constexpr int kAudioGroupCount = 4; ///< 3 before spec 035 (Interface appended: old values unchanged)

/// The largest sound load_sound() decodes, in bytes of 16-bit samples: 4 MiB, about 65 s mono or 32 s stereo
/// at 32 kHz (spec 035 FR-10). Longer audio is music (streamed).
inline constexpr std::size_t kMaxSoundBytes = 4u * 1024 * 1024;

/// What a sound file holds, read without decoding it (audio::sound_info, spec 035 FR-9; experimental).
struct SoundInfo {
    std::uint32_t frames = 0; ///< sample frames (samples per channel)
    std::uint32_t rate = 0;   ///< Hz
    int channels = 0;         ///< channel count: 1 or 2
    std::size_t bytes = 0;    ///< the memory load_sound() takes for it (16-bit: frames × channels × 2)
    float seconds = 0.0f;     ///< frames / rate
    bool fits() const { return bytes > 0 && bytes <= kMaxSoundBytes; }
};

/// How a group ducks (spec 035 FR-2, FR-3; experimental). Times in seconds, turned into whole 60 Hz frames when the
/// call is made (round(seconds × 60), at most an hour).
struct Duck {
    float level = 0.3f;   ///< 0..1: the factor the group moves to
    float attack = 0.15f; ///< seconds to reach `level`
    float hold = 0.5f;    ///< seconds it stays down after the release is asked
    float release = 0.5f; ///< seconds back to 1 after the hold
};
inline constexpr int kMaxDuckRules = 4;

/// A sound decoded into memory (16-bit samples). Move-only; freed when destroyed or reset() — voices
/// still playing it stop first. Harmless after nnh::shutdown() (it just becomes invalid).
class Sound {
public:
    Sound() = default;
    ~Sound() { reset(); }
    Sound(Sound&& other) noexcept;
    Sound& operator=(Sound&& other) noexcept;
    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;

    /// Stops its voices and frees it now. The Sound becomes empty.
    void reset();
    bool valid() const;
    /// Length in seconds at normal pitch.
    float duration() const;

private:
    friend struct SoundAccess;
    int slot_ = -1;
    std::uint32_t generation_ = 0;
};

/// Loads a sound from the game's assets: `path` without extension, "sfx/jump" → sfx/jump.wav, else
/// sfx/jump.ogg. WAV: PCM 8 or 16-bit; both mono or stereo, 8000–48000 Hz (the build checks this).
/// Load time only (decodes the whole file; use music for long tracks).
/// Errors: NotFound, InvalidArgument (bad path), Unsupported (format), Corrupted, OutOfMemory,
/// LimitReached (AppConfig::audio.max_sounds loaded, or over kMaxSoundBytes decoded), Unsupported before init().
Result<Sound> load_sound(const char* path);

/// One playing instance of a sound. A value: copy it freely; once the voice ends (or was stopped or
/// replaced by another sound) the handle is stale and every call with it does nothing.
struct Voice {
    std::uint16_t index = 0;
    std::uint16_t generation = 0; ///< 0 = no voice (e.g. play() dropped the sound)
    bool operator==(const Voice&) const = default;
};

struct PlayOptions {
    float volume = 1.0f;  ///< 0..1
    float pan = 0.0f;     ///< -1 left .. 0 both .. +1 right (balance: the centre is at full volume)
    float pitch = 1.0f;   ///< 0.25..4; changes speed too
    bool loop = false;    ///< repeats until stop()
    AudioGroup group = AudioGroup::Effects;
    std::uint8_t priority = 128; ///< when every voice is busy, a new sound replaces the lowest-priority
                                 ///< (then oldest) one if that priority is not higher than its own
};

/// Published in nnh::frame() when a voice played to its end (not for stop() or a replaced voice).
struct SoundFinished {
    Voice voice;
};

namespace audio {

/// Plays a sound. Values out of range are clamped. @return the voice, or a {} voice if the sound is
/// invalid or every voice is busy with higher priorities (logged once per sound).
Voice play(const Sound& sound, const PlayOptions& options = {});
void stop(Voice voice);
void set_paused(Voice voice, bool paused);
void set_volume(Voice voice, float volume);
void set_pan(Voice voice, float pan);
void set_pitch(Voice voice, float pitch);
/// True from play() until the voice ends, is stopped or replaced (paused voices are playing).
bool playing(Voice voice);

void set_volume(AudioGroup group, float volume); ///< 0..1, default 1
float volume(AudioGroup group);
void set_master_volume(float volume);           ///< 0..1, default 1
float master_volume();
/// Pauses or resumes every voice of a group (e.g. effects during a pause menu).
void set_paused(AudioGroup group, bool paused);
bool paused(AudioGroup group);

/// False when the system has no audio output (a 3DS without its DSP firmware, a PC without a sound
/// device): everything still works — loads, voices, events — silently. The reason is logged once.
bool available();

// --- Spec 035 (experimental): fades, position, ducking, sound facts -----------------------------------------------

/// Moves a voice's own volume to `volume` (0..1) in whole frames, from the next nnh::frame(); also during a scene
/// transition. Waits while the voice or its group is paused (and under the debug pause). A later set_volume() or
/// fade() on the voice replaces it. A stale handle does nothing.
void fade(Voice voice, float volume, float seconds);
/// Fades to 0, then stops the voice (no SoundFinished, like stop()).
void fade_out(Voice voice, float seconds);
/// Seconds of the clip a voice has played (looping voices wrap); 0 for a stale handle. Follows the audio output:
/// for presentation (a subtitle, a meter), not part of the "same bits everywhere" promise.
float position(Voice voice);

/// Ducks a group: down to duck.level over duck.attack, until release_duck(). The duck multiplies the group
/// (voice × group × duck × master); set_volume(group) and volume(group) never see it. Music ducks its streams.
void duck(AudioGroup group, const Duck& duck);
/// After the duck's hold, back to 1 over its release.
void release_duck(AudioGroup group);
/// The group's current duck factor (the lowest of its ducks and rules), 0..1; 1 when nothing ducks it.
float duck_level(AudioGroup group);
/// While any voice of `sounding` plays (paused voices don't count), duck `target` (music tracks are not voices).
/// A rule for the same pair is replaced. Seen from the next nnh::frame(). Errors: LimitReached (kMaxDuckRules
/// rules), InvalidArgument (sounding == target), Unsupported before init().
Result<void> duck_while(AudioGroup sounding, AudioGroup target, const Duck& duck);
/// Removes the pair's rule; its duck releases as the rule asked (hold, then release).
void stop_ducking(AudioGroup sounding, AudioGroup target);

/// A sound's facts without loading it, by asset path ("speech/line1" → .wav, else .ogg): reads a bounded part of the
/// file; needs the assets, not audio output or a sound slot. Errors: NotFound, InvalidArgument, Unsupported (format),
/// Corrupted (never a guess), Unsupported before nnh::init().
Result<SoundInfo> sound_info(const char* path);
/// The same over a file's bytes (a WAV or Ogg Vorbis file): a pure function, also before nnh::init() (host tests).
Result<SoundInfo> sound_info(const void* bytes, std::size_t size);

} // namespace audio

/// Plays at most one voice (spec 035 FR-6; experimental): play() on a sounding channel replaces its voice. A value
/// the game owns; destroying it does not stop its voice. ("Channel" is never a file's channel count.)
/// @code
/// nnh::SoundChannel radio({.cut_fade = 0.03f});
/// radio.play(line1);            // Dialogue group, priority 192
/// radio.play(line2);            // line1 fades out over 30 ms, quietly; line2 plays
/// @endcode
class SoundChannel {
public:
    struct Options {
        AudioGroup group = AudioGroup::Dialogue;
        std::uint8_t priority = 192;
        float cut_fade = 0.0f; ///< seconds a replaced voice fades out over before it stops (0: cut at once)
    };
    SoundChannel() = default;
    explicit SoundChannel(const Options& options) : options_(options) {}

    /// Plays `sound` with `options` (its group and priority are the channel's), replacing the voice it plays (no
    /// SoundFinished for that one; with a cut fade its handle stays live until the fade ends). On a paused channel
    /// the new voice starts paused and the replaced one is cut at once (it is silent: no fade). @return the voice, or {} if it was dropped (every voice busy).
    Voice play(const Sound& sound, PlayOptions options = {});
    void stop();
    void set_paused(bool paused);
    bool paused() const { return paused_; }
    bool playing() const;   ///< its voice is live (a paused voice is playing)
    Voice voice() const;    ///< {} when nothing plays
    float position() const; ///< audio::position(voice())

private:
    Options options_{};
    Voice voice_{};
    bool paused_ = false;
};

/// Published in nnh::frame() when a track that doesn't loop has played to its end (not for stop(), a
/// replaced track or the one a crossfade fades out).
struct MusicFinished {};

/// Music: one track at a time (two during a crossfade), streamed from the assets while the game runs,
/// so memory doesn't grow with its length. Plays in AudioGroup::Music.
/// @code
/// nnh::music::play("music/forest", {.fade_in = 1.0f});              // assets/music/forest.ogg
/// nnh::music::crossfade("music/boss", 2.0f);
/// @endcode
namespace music {

struct Options {
    bool loop = true;
    /// Where a loop restarts, in frames (samples per channel). 0 = the file's LOOPSTART tag if it has
    /// one, else the start. An intro before it plays once.
    std::uint32_t loop_start = 0;
    float volume = 1.0f;  ///< 0..1, times the Music group and master volume
    float fade_in = 0.0f; ///< seconds
    /// Experimental: read the whole file into memory when the track starts, so no file is read while it plays (a
    /// track streamed from the 3DS's romfs pays milliseconds per read). Costs the file's size on the heap (tag
    /// `audio`) until the track ends, twice during a crossfade between two preloaded tracks; worth it for Ogg
    /// (~15 KB per second at 32 kHz stereo), rarely for WAV. Decoding still happens a frame's worth at a time.
    /// Ignored by play(const Sound&) and crossfade(const Sound&), which play from memory already.
    ///
    /// What play() and crossfade() cost (D74): opening the file, an Ogg track's length (the file's last window, one
    /// read) and headers, a looping Ogg track's search for its loop point's page (the file from its first audio page
    /// to that point, in 16 KB windows), the whole file with `preload`, then the first three buffers decoded (about 13 ms
    /// each on an Old 3DS at 32 kHz stereo; a WAV track reads four). The frames that follow decode the rest a frame's
    /// worth at a time. None of it is spread over frames: call them where a slow frame doesn't show (a scene change,
    /// a crossfade's start is a slow frame too).
    bool preload = false;
};

/// Plays `path` (without extension: .wav, else .ogg, like load_sound) from the start, replacing any
/// music at once. Errors: like load_sound, plus InvalidArgument for a loop point past the end and
/// OutOfMemory if the decoder's memory (~256 KB per Ogg track) can't be allocated.
Result<void> play(const char* path, const Options& options = {});
/// Fades the current track out and `path` in, over `seconds`. Without current music, plays it with
/// that fade-in. A track still fading out from an earlier crossfade stops at once.
Result<void> crossfade(const char* path, float seconds, const Options& options = {});
/// Stops the current track, at once or fading out over `fade_out` seconds. No MusicFinished.
void stop(float fade_out = 0.0f);
void set_paused(bool paused);
bool paused();
/// The current track's own volume (0..1); fades multiply it.
void set_volume(float volume);
/// True while a current track plays (paused counts; one fading out after stop() doesn't).
bool playing();
/// Seconds into the current track (loops wrap back to the loop point); 0 without music.
float position();

/// Experimental (D74, D75): what the frame loop's streaming of compressed (Ogg) tracks did since the start or the last
/// reset_stream_stats(), and the reads of every streamed track that reads ahead, for a bench to tell a slow frame's
/// cause. Counted in every build (a few integers per frame or read).
inline constexpr std::uint32_t kNoStreamQueued = ~std::uint32_t{0}; ///< least_queued before any top-up
struct StreamStats {
    std::uint32_t whole_fills = 0;     ///< buffers finished whole because fewer than 1.5 buffers were queued
    std::uint32_t most_in_a_frame = 0; ///< the most frames one track decoded in one frame
    std::uint32_t least_queued = kNoStreamQueued; ///< the fewest frames the platform held when a frame topped a track up
    /// Read-ahead (D75; streamed tracks on a platform that reads ahead, the 3DS): reads copied from memory, of them those
    /// that first waited for a read-ahead read in flight, reads that went to the file (a seek elsewhere, the ring not
    /// filled yet), and the longest of those in ns (a miss while the platform reads the same file ahead waits for that
    /// read first: up to two reads). All 0 in the simulator, which reads when asked.
    std::uint32_t ahead_hits = 0;
    std::uint32_t ahead_waits = 0;
    std::uint32_t ahead_misses = 0;
    std::int64_t slowest_miss_ns = 0;
    /// With set_read_ahead_check(true): hits whose bytes were read again from the file and compared, and of them those
    /// that differed (must stay 0).
    std::uint32_t ahead_checked = 0;
    std::uint32_t ahead_mismatches = 0;
};
StreamStats stream_stats();
void reset_stream_stats();
/// Experimental (D75), Debug and Development builds (Release: does nothing): from the next streamed play() on, the
/// platform reads each read-ahead hit's bytes again from the file and compares them (StreamStats::ahead_checked,
/// ahead_mismatches). It doubles the reads (timings mean little while it is on), so it is off by default; the audio
/// example's HOME/sleep page turns it on, its bench off. A track already playing keeps how it started.
void set_read_ahead_check(bool on);

/// Music from memory (spec 035 FR-8; experimental): a Sound the game holds, with every option and query of a streamed
/// track (loop points; loop_start 0 = the LOOPSTART tag its Ogg file had; crossfades to and from streamed tracks).
/// No file is read while it plays. The game keeps the Sound alive; resetting it stops the music (no MusicFinished);
/// a hot reload of its file goes on at the same sample. Errors: InvalidArgument (an invalid Sound, a loop point past
/// the end), Unsupported before init().
Result<void> play(const Sound& sound, const Options& options = {});
Result<void> crossfade(const Sound& sound, float seconds, const Options& options = {});

} // namespace music
} // namespace nnh
