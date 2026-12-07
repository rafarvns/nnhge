#include "audio/duck.hpp"

#include "audio/mix.hpp"

namespace nnh::detail {

DuckFrames to_frames(const Duck& duck) {
    return DuckFrames{clamp_volume(duck.level), frames_from_seconds(duck.attack), frames_from_seconds(duck.hold),
                      frames_from_seconds(duck.release)};
}

void DuckEnvelope::down(const DuckFrames& d) {
    d_ = d;
    ramp_ = Ramp::between(ramp_.value(), d.level, d.attack);
    phase_ = Phase::Down;
}

void DuckEnvelope::start_up() {
    ramp_ = Ramp::between(ramp_.value(), 1.0f, d_.release);
    phase_ = ramp_.finished() ? Phase::Idle : Phase::Up;
}

void DuckEnvelope::release() {
    if (phase_ != Phase::Down) return;
    hold_left_ = d_.hold;
    phase_ = Phase::Holding;
    if (hold_left_ == 0) start_up();
}

void DuckEnvelope::step() {
    switch (phase_) {
    case Phase::Idle:
        return;
    case Phase::Down:
        ramp_.step();
        return;
    case Phase::Holding:
        ramp_.step(); // an attack still running goes on during the hold
        if (hold_left_ > 0) --hold_left_;
        if (hold_left_ == 0) start_up();
        return;
    case Phase::Up:
        ramp_.step();
        if (ramp_.finished()) phase_ = Phase::Idle;
        return;
    }
}

Ducker::Added Ducker::add_rule(AudioGroup sounding, AudioGroup target, const DuckFrames& d) {
    Rule* free_rule = nullptr;
    for (Rule& r : rules_) {
        if (r.active && r.sounding == sounding && r.target == target) {
            r.d = d;
            if (r.was_sounding) r.envelope.down(d); // from where it is to the new level
            return Added::Ok;
        }
        if (!r.active && free_rule == nullptr) free_rule = &r;
    }
    if (free_rule == nullptr) return Added::Full;
    *free_rule = Rule{true, false, sounding, target, d, DuckEnvelope{}};
    return Added::Ok;
}

void Ducker::remove_rule(AudioGroup sounding, AudioGroup target) {
    for (Rule& r : rules_) {
        if (!r.active || r.sounding != sounding || r.target != target) continue;
        r.envelope.release();
        // The group keeps the lowest of the two releasing envelopes (a higher one is hidden by the lower anyway).
        DuckEnvelope& keep = removed_[index(target)];
        if (r.envelope.value() <= keep.value()) keep = r.envelope;
        r = Rule{};
        return;
    }
}

int Ducker::rule_count() const {
    int n = 0;
    for (const Rule& r : rules_) n += r.active ? 1 : 0;
    return n;
}

void Ducker::step(const bool sounding[kAudioGroupCount]) {
    for (Rule& r : rules_) {
        if (!r.active) continue;
        const bool now = sounding[index(r.sounding)];
        if (now && !r.was_sounding) r.envelope.down(r.d);
        if (!now && r.was_sounding) r.envelope.release();
        r.was_sounding = now;
        r.envelope.step();
    }
    for (int g = 0; g < kAudioGroupCount; ++g) {
        manual_[g].step();
        removed_[g].step();
    }
}

float Ducker::factor(AudioGroup group) const {
    const int g = index(group);
    float f = manual_[g].value() < removed_[g].value() ? manual_[g].value() : removed_[g].value();
    for (const Rule& r : rules_) {
        if (r.active && r.target == group && r.envelope.value() < f) f = r.envelope.value();
    }
    return f;
}

bool Ducker::busy() const {
    for (int g = 0; g < kAudioGroupCount; ++g) {
        if (manual_[g].phase() != DuckEnvelope::Phase::Idle || removed_[g].phase() != DuckEnvelope::Phase::Idle) return true;
    }
    return rule_count() > 0;
}

} // namespace nnh::detail
