// Ducking (nnh::audio::duck, release_duck, duck_level, duck_while, stop_ducking; spec 035 FR-1 to FR-3). The ducks and
// rules live in the mixer step (mix_frame.cpp), which moves them once per nnh::frame().

#include "audio/audio_internal.hpp"
#include "audio/mix_internal.hpp"

namespace nnh::audio {

namespace {

bool valid(AudioGroup g) { return static_cast<int>(g) < kAudioGroupCount; }

} // namespace

void duck(AudioGroup group, const Duck& d) {
    if (!detail::audio_state().ready || !valid(group)) return;
    detail::mixing_register();
    detail::ducker().duck(group, detail::to_frames(d));
}

void release_duck(AudioGroup group) {
    if (!detail::audio_state().ready || !valid(group) || detail::audio_state().mixing == nullptr) return;
    detail::ducker().release(group);
}

float duck_level(AudioGroup group) { return valid(group) ? detail::audio_state().mixer.duck(group) : 1.0f; }

Result<void> duck_while(AudioGroup sounding, AudioGroup target, const Duck& d) {
    if (!detail::audio_state().ready) return Error::make(ErrorCode::Unsupported, "duck_while before nnh::init()");
    if (!valid(sounding) || !valid(target)) return Error::make(ErrorCode::InvalidArgument, "duck_while: not a group");
    if (sounding == target) return Error::make(ErrorCode::InvalidArgument, "duck_while: a group can't duck itself");
    detail::mixing_register();
    if (detail::ducker().add_rule(sounding, target, detail::to_frames(d)) == detail::Ducker::Added::Full) {
        return Error::make(ErrorCode::LimitReached, "duck_while: %d rules already (kMaxDuckRules)", kMaxDuckRules);
    }
    return {};
}

void stop_ducking(AudioGroup sounding, AudioGroup target) {
    if (!detail::audio_state().ready || detail::audio_state().mixing == nullptr) return;
    detail::ducker().remove_rule(sounding, target);
}

} // namespace nnh::audio
