#pragma once
// Ducking (spec 035 FR-1 to FR-3, D60): the duck envelope (idle → down → holding → up → idle, in whole frames) and the
// Ducker, which owns every envelope that can lower a group: one manual envelope per group (audio::duck), the rules
// ("while S sounds, duck T", at most kMaxDuckRules, named by their pair), and one envelope per group that finishes the
// release of a removed rule. A group's factor is the lowest of the envelopes that target it. Pure; tested in
// tests/audio/test_duck.cpp and test_duck_rules.cpp.

#include <cstdint>

#include "audio/ramp.hpp"
#include "nnh/audio.hpp"

namespace nnh::detail {

/// A Duck with its times in whole frames and its level clamped to 0..1.
struct DuckFrames {
    float level = 1.0f;
    std::uint32_t attack = 0;
    std::uint32_t hold = 0;
    std::uint32_t release = 0;
};

DuckFrames to_frames(const Duck& duck);

class DuckEnvelope {
public:
    enum class Phase : std::uint8_t { Idle, Down, Holding, Up };

    /// Moves to `d.level` over `d.attack` frames, from the current value (no jump); stays down until release().
    void down(const DuckFrames& d);
    /// After the hold, back to 1 over the release. Only while down (idle, holding or up: nothing changes).
    void release();
    /// One frame.
    void step();
    float value() const { return ramp_.value(); }
    Phase phase() const { return phase_; }

private:
    void start_up();

    DuckFrames d_{};
    Ramp ramp_{};
    std::uint32_t hold_left_ = 0;
    Phase phase_ = Phase::Idle;
};

class Ducker {
public:
    enum class Added : std::uint8_t { Ok, Full };

    void duck(AudioGroup group, const DuckFrames& d) { manual_[index(group)].down(d); }
    void release(AudioGroup group) { manual_[index(group)].release(); }

    /// A rule for the pair (replaces the pair's rule; a sounding one moves to the new level from where it is).
    Added add_rule(AudioGroup sounding, AudioGroup target, const DuckFrames& d);
    /// Removes the pair's rule; its duck releases as the rule asked (hold, then release).
    void remove_rule(AudioGroup sounding, AudioGroup target);
    int rule_count() const;

    /// One frame: rules whose group started or stopped sounding go down or release, then every envelope steps.
    void step(const bool sounding[kAudioGroupCount]);
    /// The lowest envelope that targets `group` (1 when none).
    float factor(AudioGroup group) const;
    /// True while any envelope is away from idle or a rule exists (the step has work).
    bool busy() const;

private:
    struct Rule {
        bool active = false;
        bool was_sounding = false;
        AudioGroup sounding = AudioGroup::Effects;
        AudioGroup target = AudioGroup::Effects;
        DuckFrames d{};
        DuckEnvelope envelope{};
    };
    static int index(AudioGroup g) { return static_cast<int>(g) % kAudioGroupCount; }

    DuckEnvelope manual_[kAudioGroupCount]{};
    DuckEnvelope removed_[kAudioGroupCount]{};
    Rule rules_[kMaxDuckRules]{};
};

} // namespace nnh::detail
