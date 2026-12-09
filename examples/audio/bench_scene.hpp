#pragma once
// The audio bench (spec 035 AC-12, AC-13): six cases of 600 frames (AUDIO_BENCH_FRAMES; a streamed case runs on until
// its track has looped once, at most three times as long), each with three looping
// voices: "mix" (the memory track, both ducks moving all the time), the streamed music per format ("stream ogg 32k",
// "stream ogg 32k preloaded" — the same track read whole at play(), so decoding without reads —, "stream wav 32k",
// "stream ogg 16k"), and "memory" (the memory track, ducks still). One line per case:
//   audio bench: <case> avg <ms> worst <ms> missed <n>/<frames> mix <us> music <us> loop f<n> (-1: none)
// (mix = the "audio mix" scope, music = the "audio music" scope, per frame; Development builds have the scopes), then
// the verdict: judged in Development builds (the console's 3ds-dev, pc-dev): 60 Hz in the "mix" and "memory" cases, and
// (D74; targets of the streaming plan, to be confirmed by the console run) in each streamed case at most 1 missed frame
// per 600, a loop (the case fails if its track never looped) and the "audio seek" scope's worst frame at most 5 ms; the
// "audio music" scope's worst frame at most 4 ms in the Ogg cases (the WAV case's is reported only, pending step 6, the
// read-ahead thread). A case over its target logs
//   "audio target: <case> missed <n> (at most <n>), music worst <ms> ms (at most <ms>), seek worst <ms> ms (at most <ms>), looped <yes|no|n/a>".
// Each case also logs where streaming's time went (docs/reviews/2026-12-09-music-streaming-cost.md, step 1):
//   audio parts: <case> worst frame f<n> music worst <ms> (f<n>) read <avg>/<worst> decode <avg>/<worst> seek <worst> (f<n>)
// (read, decode, seek: the "audio read", "audio decode" and "audio seek" scopes, ms; decode includes read and seek), and
// at the start one whole-file read: audio io: <KB> KB in <ms> ms (bench/wav32k.wav through assets::load).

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
    bool case_over() const;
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
    /// Where streaming's time went: per scope the case's sum, its worst frame and that frame's number.
    struct Part {
        std::int64_t sum = 0;
        std::int64_t worst = 0;
        int at = 0;
        void add(std::int64_t ns, int frame);
    };
    Part music_part_, read_, decode_, seek_;
    int worst_at_ = 0;
    int looped_at_ = -1;      ///< the frame the track went back to its loop point (-1: not yet)
    float last_position_ = 0; ///< music::position() the frame before
    bool failed_ = false;
    bool done_ = false;
};
