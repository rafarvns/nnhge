#pragma once
// The headroom probe's search (spec 038 FR-4, D70), pure: which load to try next, from the trials' outcomes. Loads are
// whole grid steps 0..K. A baseline at 0 (retried once), a binary search for the largest step that holds, then
// `confirmations` more windows at it; a failed confirmation steps down by one and confirms again. More than two step-downs,
// or a load that overshot its ask by more than a step (the clock is the limit), is inconclusive. Tested in
// tests/measure/test_headroom_search.cpp.

#include "nnh/profile.hpp"

namespace nnh::detail {

class HeadroomSearch {
public:
    /// Starts a search over steps 0..`steps` (≥ 1) that wants `confirmations` (0..5) extra windows at its result.
    void start(int steps, int confirmations);
    bool running() const { return state_ == profile::HeadroomState::Running; }
    /// The load of the next trial, in grid steps.
    int step() const { return step_; }
    /// The trial at step() ended: `held` = it lost no slot; `overshoot` = its load overshot by more than one step.
    void trial(bool held, bool overshoot);

    profile::HeadroomState state() const { return state_; }
    int best() const { return lo_; }         ///< the largest step that held (Done, not losing)
    bool losing() const { return losing_; }  ///< the baseline lost slots twice
    int confirmations() const { return confirmed_; }
    int windows() const { return windows_; }

private:
    enum class Phase : std::uint8_t { Baseline, Search, Confirm };
    void next_search_or_confirm();
    void finish(profile::HeadroomState state);

    Phase phase_ = Phase::Baseline;
    profile::HeadroomState state_ = profile::HeadroomState::Idle;
    int steps_ = 0;
    int want_ = 0;
    int lo_ = 0;
    int hi_ = 0;
    int step_ = 0;
    int confirmed_ = 0;
    int step_downs_ = 0;
    int baseline_fails_ = 0;
    int windows_ = 0;
    bool losing_ = false;
};

} // namespace nnh::detail
