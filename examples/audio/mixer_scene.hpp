#pragma once
// The mixer page (spec 008): effects, streamed music with an intro and a loop point, crossfades, the group volumes.
// A touch on the bottom screen opens the speech page (spec 035).

#include <nnh/events.hpp>

#include "demo.hpp"

class MixerScene : public nnh::Scene {
public:
    explicit MixerScene(Demo& demo) : demo_(demo) {}
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    Demo& demo_;
    const char* track_ = "calm";
    int selected_ = 0;
    int rapid_ = 0;
    int sounds_finished_ = 0;
    int music_finished_ = 0;
    nnh::Subscription on_sound_;
    nnh::Subscription on_music_;
};
