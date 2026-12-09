// Voice fades and position (nnh::audio::fade, fade_out, position; spec 035 FR-4, FR-7). A fade is a Ramp on the voice's
// own volume that the mixer step (mix_frame.cpp) moves once per nnh::frame(); a time of 0 applies at once.

#include <cmath>

#include "audio/audio_internal.hpp"

namespace nnh::audio {

namespace {

detail::VoiceState* live(Voice voice) {
    detail::AudioState& a = detail::audio_state();
    return a.ready ? a.voices.get(voice) : nullptr;
}

void start_fade(Voice voice, float target, float seconds, bool stops) {
    const std::uint32_t frames = detail::frames_from_seconds(seconds); // asserts on a bad time (FR-11)
    detail::VoiceState* v = live(voice);
    if (v == nullptr) return;
    target = detail::clamp_volume(target);
    if (frames == 0) {
        v->fading = v->fade_stops = false;
        if (stops) {
            detail::end_voice(voice.index);
            return;
        }
        v->volume = target;
        detail::send_voice_params(voice.index);
        return;
    }
    detail::mixing_register();
    v->fade = detail::Ramp::between(v->volume, target, frames);
    v->fading = true;
    v->fade_stops = stops;
}

} // namespace

void fade(Voice voice, float volume, float seconds) { start_fade(voice, volume, seconds, false); }

void fade_out(Voice voice, float seconds) { start_fade(voice, 0.0f, seconds, true); }

float position(Voice voice) {
    detail::AudioState& a = detail::audio_state();
    const detail::VoiceState* v = live(voice);
    if (v == nullptr) return 0.0f;
    const detail::SoundSlot& s = a.sounds[v->sound_slot];
    if (s.rate == 0 || s.frames == 0) return 0.0f;
    double frames = 0;
    if (a.available) {
        frames = static_cast<double>(platform::voice_position(voice.index));
    } else {
        frames = v->silent_frames;
        const double length = static_cast<double>(s.frames);
        if (v->loop) {
            frames = std::fmod(frames, length);
        } else if (frames > length) {
            frames = length;
        }
    }
    return static_cast<float>(frames / static_cast<double>(s.rate));
}

} // namespace nnh::audio

namespace nnh::detail {

/// A voice a channel replaced with a cut fade (channel.cpp): it fades out and ends without SoundFinished.
void voice_fade_out_quietly(Voice voice, float seconds) {
    if (VoiceState* v = audio_state().ready ? audio_state().voices.get(voice) : nullptr) {
        v->quiet = true;
        audio::fade_out(voice, seconds);
    }
}

} // namespace nnh::detail
