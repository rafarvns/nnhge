#pragma once
// The audio bench (spec 035 AC-12, AC-13): six cases of 600 frames (AUDIO_BENCH_FRAMES; a streamed case runs on until
// its track has looped once, at most three times as long), each with three looping
// voices: "mix" (the memory track, both ducks moving all the time), the streamed music per format ("stream ogg 32k",
// "stream ogg 32k preloaded" — the same track read whole at play(), so decoding without reads —, "stream wav 32k",
// "stream ogg 16k"), and "memory" (the memory track, ducks still). One line per case:
//   audio bench: <case> avg <ms> worst <ms> lost <n>/<frames> stalls <n> mix <us> music <us> loop f<n> (-1: none)
// (lost, stalls: spec 038's FrameMeter over the case's frames — display slots without a new picture, frames of 3 slots or
// more; avg and worst the raw frame times; mix = the "audio mix" scope, music = the "audio music" scope, per frame;
// Development builds have the scopes), then
// the verdict: judged in Development builds (the console's 3ds-dev, pc-dev): no slot lost in the "mix" and "memory" cases,
// and (D74; targets from the Old 3DS XL run of 2026-12-09) in each streamed case a loop (the case fails if its track never
// looped), the "audio seek" scope's worst frame at most 5 ms and at most 1 slot lost per 600 frames; the "audio music"
// scope's worst frame at most 8.5 ms in the Ogg cases (a packet's decoding) and 2 ms in the WAV case (D75: with the
// read-ahead thread a buffer's read is a copy; confirmed by the console run of 2026-12-09). A case over its target logs
//   "audio target: <case> lost <n> (at most <n>), music worst <ms> ms (at most <ms>), seek worst <ms> ms (at most <ms>), looped <yes|no|n/a>".
// Each case also logs where streaming's time went (docs/reviews/2026-12-09-music-streaming-cost.md, step 1):
//   audio parts: <case> worst frame f<n> music worst <ms> (f<n>) read <avg>/<worst> decode <avg>/<worst> seek <worst> (f<n>)
// (read, decode, seek: the "audio read", "audio decode" and "audio seek" scopes, ms; decode includes read and seek),
//   audio fills: <case> whole <n> (f<n>) queued min <frames> decoded max <frames> (f<n>) decode-only <ms> (f<n>)
// (music::stream_stats() over the case: buffers finished whole because the queue was low and the frame of the first,
// the fewest frames queued when a frame topped the track up (-1: none, a WAV or memory track), the most frames decoded
// in one frame and where; decode-only = decode - read - seek, the worst frame),
//   audio ahead: <case> hits <n> waits <n> misses <n> slowest miss <ms> ms
// (D75, music::stream_stats() over the case: reads copied from the platform's read-ahead, those of them that waited for
// its read in flight, reads that went to the file and the slowest of those; all 0 in the simulator, which reads when
// asked), and
// at the start one whole-file read: audio io: <KB> KB in <ms> ms (bench/wav32k.wav through assets::load).

#include <cstdint>

#include <nnh/profile.hpp>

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
    nnh::profile::FrameMeter meter_; ///< slots lost and stalls over the case (the settling frames left out)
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
    Part music_part_, read_, decode_, seek_, decode_only_;
    std::uint32_t whole_fills_ = 0;  ///< music::stream_stats() the frame before
    std::uint32_t most_decoded_ = 0;
    int first_whole_at_ = -1;  ///< the frame of the case's first whole fill (-1: none)
    int most_decoded_at_ = -1; ///< the frame stream_stats().most_in_a_frame last grew
    int worst_at_ = 0;
    int looped_at_ = -1;      ///< the frame the track went back to its loop point (-1: not yet)
    float last_position_ = 0; ///< music::position() the frame before
    bool failed_ = false;
    bool done_ = false;
};
