#pragma once
// The example's bench (spec 037 AC-10; X on the showcase or DETERMINISM_DEMO=bench): 1,000 calls of each tool per
// frame for 120 frames, then one line per tool — `determinism bench: <tool> avg X ms worst Y ms (target < Z ms)
// PASS|FAIL` — and the verdict. Targets are for the Old 3DS in a Development build; Debug logs `not judged`.

class DeterminismBench {
public:
    void start();
    /// Once per frame while running: times this frame's 1,000 calls of every tool; reports at the end.
    void update();
    bool running() const { return frame_ >= 0; }

private:
    void report() const;

    int frame_ = -1;
    double sums_[4] = {};
    double worsts_[4] = {};
    unsigned sink_ = 0; ///< every result is folded here and logged, so no call is optimised away
};
