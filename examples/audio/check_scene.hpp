#pragma once
// The self-check (spec 035): a fixed 240-frame timeline of ducks on the Interface and Dialogue groups (requests from
// the current value, holds, releases, a new request during a release, clamped levels, times rounded to frames) read
// every frame into a checksum. Ducks move in whole frames from float arithmetic only, so the sum is the same on the PC
// and the 3DS: "audio: PASS <sum>" when it equals the simulator's, "audio: FAIL <sum>" when not. Then it pops.

#include <nnh/checksum.hpp>

#include "demo.hpp"

/// The sum the simulator gives (recorded 2026-12-07, pc-debug); the console must match.
inline constexpr std::uint32_t kAudioSelfCheck = 0x2611094Fu;

class CheckScene : public nnh::Scene {
public:
    void on_enter() override;
    void update() override;
    void draw() override;

private:
    int frame_ = 0;
    nnh::Checksum sum_{};
    bool done_ = false;
};
