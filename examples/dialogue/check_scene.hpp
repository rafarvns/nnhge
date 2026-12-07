#pragma once
// The self-check (spec 036 AC-7, FR-17): a fixed 600-frame timeline of two queues (voiced, text-only and keyed lines,
// advances, a cut, a pause, a clear, an explicit duration; a fixed pace) and a cinematic mode with no input. Every frame
// folds the queues' counts and the bars' progress into one checksum; every event (lines started and ended with their
// reason, idle, the mode's start and end) is folded with its frame when delivered. Lines are timed from the clips'
// sample frames and rates, not from the audio output: "dialogue: PASS <sum>" when it equals the simulator's (the same
// on the Linux VM and the 3DS), "dialogue: FAIL <sum>" when not. Then it goes back to the radio page (or quits when
// started alone).

#include <nnh/checksum.hpp>

#include "demo.hpp"

/// The sum the simulator gives (recorded 2026-12-07, pc-debug); the Linux VM and the console must match.
inline constexpr std::uint32_t kDialogueSelfCheck = 0x30B775F9u;

class CheckScene : public nnh::Scene {
public:
    CheckScene(Demo& demo, bool alone);
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    void script(int f);

    Demo& demo_;
    bool alone_;
    nnh::DialogueQueue a_, b_;
    nnh::Cinematic mode_;
    nnh::Subscription started_, ended_, idle_, mode_started_, mode_ended_;
    int frame_ = 0;
    nnh::Checksum sum_{};
    bool done_ = false;
};
