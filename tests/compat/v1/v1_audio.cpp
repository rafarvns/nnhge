// Frozen 1.x compatibility check (spec 034 FR-12; README.md): sounds, voices, groups and music (spec 008),
// written against docs/api/audio.md. Compiled, never run.

#include <nnh/audio.hpp>
#include <nnh/events.hpp>

namespace compat_v1 {

void play_audio() {
    nnh::Result<nnh::Sound> jump = nnh::load_sound("sfx/jump");
    if (jump.ok()) {
        const nnh::Voice v = nnh::audio::play(jump.value(), {.volume = 0.8f,
                                                             .pan = -0.5f,
                                                             .pitch = 1.2f,
                                                             .group = nnh::AudioGroup::Effects,
                                                             .priority = 200});
        nnh::audio::set_volume(v, 0.5f);
        if (nnh::audio::playing(v)) nnh::audio::stop(v);
    }
    nnh::audio::set_volume(nnh::AudioGroup::Music, 0.7f);
    nnh::audio::set_master_volume(1.0f);
    nnh::audio::set_paused(nnh::AudioGroup::Dialogue, true);
    (void)nnh::audio::available();
    (void)nnh::music::play("music/title", {.loop = true});
    (void)nnh::music::crossfade("music/level1", 1.5f);
    if (nnh::music::playing()) nnh::music::stop(0.5f);
    nnh::Subscription done = nnh::events::subscribe<nnh::SoundFinished>([](const nnh::SoundFinished&) {});
    nnh::Subscription ended = nnh::events::subscribe<nnh::MusicFinished>([](const nnh::MusicFinished&) {});
}

} // namespace compat_v1
