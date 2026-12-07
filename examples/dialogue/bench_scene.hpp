#pragma once
// The bench (spec 036 AC-9; targets, budgets from the console run): every frame for 600 frames, eight queues with lines
// coming in (one voiced) are updated, eight cinematic modes are updated and one draws its bars, and one subtitle is
// drawn; each kind is timed per call. The frame times are counted against 60 Hz. Judged in Development builds only
// ("not judged" elsewhere): "dialogue bench: PASS" or "FAIL (<what>)".

#include "demo.hpp"

class BenchScene : public nnh::Scene {
public:
    BenchScene(Demo& demo, bool alone);
    void on_enter() override;
    void on_exit() override;
    void update() override;
    void draw() override;

private:
    static constexpr int kQueues = 8;
    void report();

    Demo& demo_;
    bool alone_;
    nnh::DialogueQueue queues_[kQueues];
    nnh::Cinematic modes_[kQueues];
    int frame_ = -1;
    int late_ = 0;
    double sums_[3] = {};
    double worsts_[3] = {};
};
