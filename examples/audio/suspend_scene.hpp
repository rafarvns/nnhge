#pragma once
// The HOME and sleep check (D75: the read-ahead thread across a suspend): streamed WAV music (bench/wav32k, a read every
// ~8 frames) plays while the maintainer does what the bottom screen says: press HOME, come back, press A; close the
// lid, open it, press A. After each, the page watches 120 frames: the music must still play, its position must move on
// at least 100 of them, and no warning or error may have been logged since the page opened. Then it shows and logs
//   audio suspend: <HOME|sleep> away <s> s, position moved on <n>/120 frames, warnings <n>: ok|FAIL
//   audio suspend: PASS|FAIL
// (`away` is the longest pause between two frames the clock saw: information only, the 3DS's tick may stop in
// sleep). Opened by D-Pad Down on the speech page (AUDIO_DEMO=suspend in the simulator). Console:
//   nnh run audio --keep-open --script examples/audio/tests/suspend.nnhs
// (the script only opens the page and gives the controls back: sleep turns the Wi-Fi off, so the verdict is read
// on the screen).

#include <nnh/time.hpp>

#include "demo.hpp"

class SuspendScene : public nnh::Scene {
public:
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    enum class Step : int { Home, CheckHome, Sleep, CheckSleep, Done };
    static void count_warning(nnh::LogLevel level, const char* line, void* user);
    void finish_check(const char* what);

    Step step_ = Step::Home;
    int frame_ = 0;            ///< frames of the current check
    int moved_ = 0;            ///< of them, frames whose music::position() differed from the frame before
    float last_position_ = 0;
    nnh::Duration last_now_{};
    std::int64_t away_ns_ = 0; ///< the longest pause between two frames since the step began
    int warnings_ = 0;         ///< warning and error lines since the page opened
    bool failed_ = false;
};
