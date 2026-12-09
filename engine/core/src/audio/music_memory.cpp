// Music from memory (nnh::music::play/crossfade with a Sound; spec 035 FR-8, D60, Q8, Q10): a third source of a track
// slot, copying the Sound's 16-bit samples into the same stream buffers a streamed track fills, so loop points,
// crossfades, fades, pause, position() and MusicFinished are the streamed code unchanged. No file is read while it
// plays. A Sound reset while it plays stops it without an event; a hot reload of the Sound's file goes on at the same
// sample in the new samples. Tests: tests/audio/test_music_memory.cpp, test_music.cpp (both sources).

#include "audio/audio_internal.hpp"
#include "audio/music_slots.hpp"

namespace nnh {

namespace detail::tracks {

namespace {

/// Opens the Sound behind sound slot `*context` in the slot's track (its loop option again).
Result<void> reopen_memory(Slot& s, const void* context) {
    const SoundSlot& sound = audio_state().sounds[*static_cast<const int*>(context)];
    return s.track.open_memory(sound.pcm, sound.frames, sound.channels, sound.rate, s.loop_option, sound.loop_start,
                               s.track.loops());
}

Result<void> open_slot_memory(int i, int sound_slot, const music::Options& options, float fade_in) {
    const SoundSlot& sound = audio_state().sounds[sound_slot];
    Slot& s = g_slots[i];
    auto opened = s.track.open_memory(sound.pcm, sound.frames, sound.channels, sound.rate, options.loop_start,
                                      sound.loop_start, options.loop);
    if (!opened) {
        close_slot(i);
        return opened.error();
    }
    start_slot(i, options, fade_in);
    s.sound_slot = sound_slot;
    return {};
}

} // namespace

void sound_gone(int sound_slot) {
    for (int i = 0; i < platform::kStreams; ++i) {
        if (g_slots[i].active && g_slots[i].sound_slot == sound_slot) close_slot(i); // no MusicFinished
    }
}

void sound_reloaded(int sound_slot) {
    for (int i = 0; i < platform::kStreams; ++i) {
        if (g_slots[i].active && g_slots[i].sound_slot == sound_slot) {
            resume_reopened(i, reopen_memory, &sound_slot, "a reloaded Sound");
        }
    }
}

} // namespace detail::tracks

namespace {

using namespace detail::tracks;

Result<void> start_memory(const Sound& sound, const music::Options& options, bool crossfade, float seconds) {
    if (!detail::audio_state().ready) return Error::make(ErrorCode::Unsupported, "music before nnh::init()");
    const int sound_slot = SoundAccess::slot(sound);
    if (detail::sound_get(sound_slot, SoundAccess::generation(sound)) == nullptr) {
        return Error::make(ErrorCode::InvalidArgument, "music: the Sound is not loaded");
    }
    const int previous = current_slot();
    auto target = slot_for_new();
    if (!target) return target.error();
    auto opened = open_slot_memory(target.value(), sound_slot, options, crossfade ? seconds : options.fade_in);
    if (!opened) return opened.error();
    take_over(previous, target.value(), crossfade, seconds);
    return {};
}

} // namespace

namespace music {

Result<void> play(const Sound& sound, const Options& options) { return start_memory(sound, options, false, 0.0f); }

Result<void> crossfade(const Sound& sound, float seconds, const Options& options) {
    return start_memory(sound, options, true, seconds);
}

} // namespace music
} // namespace nnh
