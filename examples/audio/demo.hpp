#pragma once
// What the audio example's scenes share: the sounds, the scenes (for moving between them) and the log channel.

#include <nnh/audio.hpp>
#include <nnh/log.hpp>
#include <nnh/scene.hpp>

NNH_LOG_CHANNEL_EXTERN(demo);

struct Demo {
    nnh::Sound jump, coin, hit, chime; ///< the mixer page's effects
    nnh::Sound lines[3];               ///< the speech page's radio lines (Dialogue)
    nnh::Sound wind;                   ///< an ambience loop (Effects)
    nnh::Sound memory_track;           ///< music played from memory (loaded by the speech page, kept for the bench)
    nnh::Scene* mixer = nullptr;
    nnh::Scene* speech = nullptr;
    nnh::Scene* check = nullptr;
    nnh::Scene* bench = nullptr;
    nnh::Scene* suspend = nullptr;
};

/// load_sound() with the error logged; an empty Sound on failure.
nnh::Sound load(const char* path);

/// The speech page's two rules: while a Dialogue voice plays, Music ducks to 0.3 and Effects to 0.5.
void add_speech_rules();
void remove_speech_rules();
