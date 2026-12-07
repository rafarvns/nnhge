#pragma once
// The audio bench (spec 035 AC-12, AC-13): five cases of 600 frames (AUDIO_BENCH_FRAMES), each with three looping
// voices: "mix" (the memory track, both ducks moving all the time), the streamed music per format ("stream ogg 32k",
// "stream wav 32k", "stream ogg 16k"), and "memory" (the memory track, ducks still). One line per case:
//   audio bench: <case> avg <ms> worst <ms> missed <n>/<frames> mix <us> music <us>
// (mix = the "audio mix" scope, music = the "audio music" scope, per frame; Development builds have the scopes), then
// the verdict: judged in Development builds (the console's 3ds-dev, pc-dev): 60 Hz in the "mix" and "memory" cases.

#include <cstdint>

#include "demo.hpp"

class BenchScene : public nnh::Scene {
public:
    explicit BenchScene(Demo& demo) : demo_(demo) {}
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    void start_case();
    void finish_case();

    Demo& demo_;
    nnh::Voice voices_[3]{};
    int frames_per_case_ = 600;
    int case_ = 0;
    int frame_ = 0;
    int missed_ = 0;
    std::int64_t sum_ns_ = 0;
    std::int64_t worst_ns_ = 0;
    std::int64_t mix_ns_ = 0;
    std::int64_t music_ns_ = 0;
    bool failed_ = false;
    bool done_ = false;
};
