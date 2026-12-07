// nnh::SoundChannel (spec 035 FR-6, FR-7): at most one voice; play() replaces it without SoundFinished, at once or
// after a short cut fade (the replaced voice is marked quiet, so it publishes nothing even if it ends during the fade).
// Built on the public voice calls; the channel is a plain value the game owns.

#include "audio/audio_internal.hpp"

namespace nnh {

Voice SoundChannel::play(const Sound& sound, PlayOptions options) {
    if (audio::playing(voice_)) {
        // A paused voice is silent (nothing to click) and its fade would wait on its pause for ever: cut it at once.
        // Any time but 0 goes through the fade, so a negative or NaN one asserts (FR-11) and counts as 0 in Release.
        if (options_.cut_fade != 0.0f && !paused_) {
            detail::voice_fade_out_quietly(voice_, options_.cut_fade);
        } else {
            audio::stop(voice_);
        }
    }
    options.group = options_.group;
    options.priority = options_.priority;
    voice_ = audio::play(sound, options);
    if (paused_) audio::set_paused(voice_, true);
    return voice_;
}

void SoundChannel::stop() {
    audio::stop(voice_);
    voice_ = {};
}

void SoundChannel::set_paused(bool paused) {
    paused_ = paused;
    audio::set_paused(voice_, paused);
}

bool SoundChannel::playing() const { return audio::playing(voice_); }

Voice SoundChannel::voice() const { return audio::playing(voice_) ? voice_ : Voice{}; }

float SoundChannel::position() const { return audio::position(voice_); }

} // namespace nnh
