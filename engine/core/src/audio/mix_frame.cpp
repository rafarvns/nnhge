// The spec 035 mixer step (D60), run by audio_frame() once per nnh::frame() after the ended voices and before music:
// voice fades step (unless the voice or its group is paused; a finished fade_out stops its voice quietly), duck rules
// see which groups sound (a live, unpaused voice), every duck envelope steps, and whatever moved is re-sent to the
// platform (voice gains; the music streams when the Music factor changed). Never runs under spec 030's held ticks, so
// ducks and fades hold there (Q11). Registered on first use (FR-12). Tests: tests/audio/test_duck*.cpp,
// test_voice_fade.cpp.

#include "audio/audio_internal.hpp"
#include "audio/duck.hpp"
#include "audio/mix_internal.hpp"
#include "nnh/profile.hpp"

namespace nnh::detail {
namespace {

Ducker g_ducker;

/// Step 2: one frame of every running fade. @return whether voice `i`'s volume moved.
bool step_fade(int i) {
    AudioState& a = audio_state();
    VoiceState& v = a.voices.at(i);
    if (!v.fading || a.mixer.paused(v.paused, v.group)) return false;
    v.fade.step();
    v.volume = v.fade.value();
    if (!v.fade.finished()) return true;
    v.fading = false;
    if (v.fade_stops) {
        end_voice(i); // fade_out(): no SoundFinished, like stop()
        return false;
    }
    return true;
}

/// Whether the step has anything to do this frame: a duck or rule, or a voice fading.
bool has_work() {
    if (g_ducker.busy()) return true;
    AudioState& a = audio_state();
    for (int i = 0; i < a.voices.count(); ++i) {
        if (a.voices.at(i).active && a.voices.at(i).fading) return true;
    }
    return false;
}

void mix_frame() {
    if (!has_work()) return; // idle: no scope either (a game's profile shows only real work)
    NNH_PROFILE_SCOPE("audio mix");
    AudioState& a = audio_state();
    bool moved[kMaxVoices] = {};
    bool sounding[kAudioGroupCount] = {};
    for (int i = 0; i < a.voices.count(); ++i) {
        if (!a.voices.at(i).active) continue;
        moved[i] = step_fade(i);
        const VoiceState& v = a.voices.at(i);
        if (v.active && !a.mixer.paused(v.paused, v.group)) sounding[static_cast<int>(v.group) % kAudioGroupCount] = true;
    }
    bool changed[kAudioGroupCount] = {};
    if (g_ducker.busy()) {
        g_ducker.step(sounding);
        for (int g = 0; g < kAudioGroupCount; ++g) {
            const auto group = static_cast<AudioGroup>(g);
            const float f = g_ducker.factor(group);
            if (f == a.mixer.duck(group)) continue;
            a.mixer.set_duck(group, f);
            changed[g] = true;
        }
    }
    for (int i = 0; i < a.voices.count(); ++i) {
        const VoiceState& v = a.voices.at(i);
        if (v.active && (moved[i] || changed[static_cast<int>(v.group) % kAudioGroupCount])) send_voice_params(i);
    }
    if (changed[static_cast<int>(AudioGroup::Music)] && a.music != nullptr) a.music->mix_changed();
}

void mix_reset() { g_ducker = Ducker{}; }

constexpr MixHooks kHooks{mix_frame, mix_reset};

} // namespace

void mixing_register() { audio_state().mixing = &kHooks; }

Ducker& ducker() { return g_ducker; }

} // namespace nnh::detail
