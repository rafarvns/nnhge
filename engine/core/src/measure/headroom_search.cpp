// The headroom probe's search (headroom_search.hpp, spec 038 FR-4).

#include "measure/headroom_search.hpp"

namespace nnh::detail {

using profile::HeadroomState;

void HeadroomSearch::start(int steps, int confirmations) {
    *this = HeadroomSearch{};
    steps_ = steps < 1 ? 1 : steps;
    want_ = confirmations < 0 ? 0 : confirmations;
    state_ = HeadroomState::Running;
    phase_ = Phase::Baseline;
    step_ = 0;
}

void HeadroomSearch::finish(HeadroomState state) {
    state_ = state;
    step_ = 0;
}

void HeadroomSearch::next_search_or_confirm() {
    if (hi_ - lo_ > 1) {
        phase_ = Phase::Search;
        step_ = lo_ + (hi_ - lo_) / 2;
        return;
    }
    phase_ = Phase::Confirm;
    step_ = lo_;
    if (confirmed_ >= want_) finish(HeadroomState::Done);
}

void HeadroomSearch::trial(bool held, bool overshoot) {
    if (!running()) return;
    ++windows_;
    if (overshoot) {
        finish(HeadroomState::Inconclusive);
        return;
    }
    switch (phase_) {
    case Phase::Baseline:
        if (!held) {
            if (++baseline_fails_ >= 2) {
                losing_ = true;
                lo_ = 0;
                finish(HeadroomState::Done);
            }
            return; // retried once
        }
        lo_ = 0;
        hi_ = steps_ + 1;
        next_search_or_confirm();
        return;
    case Phase::Search:
        if (held)
            lo_ = step_;
        else
            hi_ = step_;
        next_search_or_confirm();
        return;
    case Phase::Confirm:
        if (held) {
            ++confirmed_;
            if (confirmed_ >= want_) finish(HeadroomState::Done);
            return;
        }
        if (lo_ == 0 || ++step_downs_ > 2) {
            finish(HeadroomState::Inconclusive);
            return;
        }
        --lo_;
        confirmed_ = 0;
        step_ = lo_;
        return;
    }
}

} // namespace nnh::detail
