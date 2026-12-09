#pragma once
// The read-ahead check (D75: the 3DS's thread that reads streamed music ahead), in two parts.
// 1. By itself (verify.nnhs runs only this): with the byte check on (music::set_read_ahead_check(true): each read-ahead
//    hit read again from the file and compared), a streamed WAV and a streamed Ogg play 420 frames each (each loops).
//    On a platform that reads ahead the reads must be copies that were checked, with no mismatch:
//      audio verify: <track> hits <n> misses <n> checked <n> mismatches <n>: ok|FAIL
//      audio verify: PASS|FAIL
// 2. With the maintainer (suspend.nnhs): streamed WAV music (bench/wav32k, a read every ~8 frames) plays while the
//    bottom screen says what to do: press HOME, come back, press A; then three times: close the lid, open it, press A
//    (a fill is in flight only ~6 % of the time: three sleeps give it more chances). After each, 120 frames are
//    watched: the music still plays, its position moves on at least 100 of them, no warning or error since the page
//    opened, and where the platform reads ahead: read-ahead hits grow, at most 1 miss, no mismatch. Then
//      audio suspend: <HOME|sleep n> away <s> s, position moved on <n>/120 frames, hits +<n> misses +<n>, warnings <n>: ok|FAIL
//      audio suspend: PASS|FAIL
//    and a big PASS or FAIL on the top screen. (`away` is the longest pause between two frames: information only.)
// The byte check doubles the reads, so this page is not a timing bench (the bench turns it off). Opened by D-Pad Down
// on the speech page (AUDIO_DEMO=suspend in the simulator); START goes back.

#include <nnh/time.hpp>

#include "demo.hpp"

class SuspendScene : public nnh::Scene {
public:
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    enum class Step : int { Verify, Verified, Home, CheckHome, Sleep, CheckSleep, Done };
    static void count_warning(nnh::LogLevel level, const char* line, void* user);
    void start_verify(int track);
    void finish_verify();
    void start_suspend();
    void start_check();
    void finish_check();

    Step step_ = Step::Verify;
    int track_ = 0;            ///< the track being verified
    int sleeps_ = 0;           ///< lid closes done
    int frame_ = 0;            ///< frames of the current part
    int moved_ = 0;            ///< of them, frames whose music::position() differed from the frame before
    float last_position_ = 0;
    nnh::Duration last_now_{};
    std::int64_t away_ns_ = 0; ///< the longest pause between two frames since the step began
    int warnings_ = 0;         ///< warning and error lines since the page opened
    bool reads_ahead_ = false; ///< the platform read ahead before the step (the 3DS)
    nnh::music::StreamStats base_{}; ///< the stats when the step's check began
    bool failed_ = false;
};
