// The example's self-check (see self_check.hpp). Compiled with -ffp-contract=off (its own float expressions).

#include "self_check.hpp"

#include <nnh/checksum.hpp>
#include <nnh/logic3d.hpp>
#include <nnh/random.hpp>
#include <nnh/smooth.hpp>
#include <nnh/step_clock.hpp>

namespace {

struct State {
    nnh::Random rng{0x037D37u, 7};
    nnh::StepClock clock{3, 10};
    float value = 0.65f;
    float target = 0.0f;
    float angle = 3.0f;
    nnh::Stepped<nnh::Vec2> point;
    nnh::Stepped<nnh::Vec3> point3;
    nnh::Stepped<nnh::Quat> turn;
    std::uint32_t steps = 0;
};

/// A value of the smoothers' documented range that is easy to reach: a multiple of 1/64 in [-512, 512).
float pick(nnh::Random& rng) { return static_cast<float>(rng.range(-32768, 32767)) * (1.0f / 64.0f); }

void one_operation(State& s, nnh::Checksum& sum) {
    nnh::Random& rng = s.rng;
    switch (rng.below(12)) {
    case 0: sum.add(rng.next()); break;
    case 1: sum.add(rng.range(-1000, 1000)).add(rng.below(7)); break;
    case 2: sum.add(rng.unit()).add(rng.range(-8.0f, 8.0f)).add(rng.chance(0.3f)).add(rng.sign()); break;
    case 3: sum.add(nnh::hash(rng.next(), s.steps, 17)).add(nnh::hash_unit(42, rng.below(1000), s.steps)); break;
    case 4: // a new target now and then; the value smoothed towards it lands and stays
        if (rng.chance(0.05f)) s.target = pick(rng);
        s.value = nnh::smooth(s.value, s.target, 0.2f);
        sum.add(s.value);
        break;
    case 5:
        s.value = nnh::approach(s.value, s.target, 0.75f);
        sum.add(s.value);
        break;
    case 6: {
        const float wanted = rng.range(-3.14f, 3.14f);
        s.angle = rng.chance(0.5f) ? nnh::smooth_angle(s.angle, wanted, 0.25f)
                                   : nnh::approach_angle(s.angle, wanted, 0.1f);
        sum.add(s.angle).add(nnh::angle_difference(s.angle, wanted));
        break;
    }
    case 7: { // the clock: rate changes, holds, steps; a 2D point stepped by it and blended between steps
        if (rng.chance(0.02f)) {
            const int numerator = rng.range(0, 5); // two statements: argument order is the compiler's choice
            s.clock.set_rate(numerator, rng.range(1, 10));
        }
        if (rng.chance(0.01f)) s.clock.hold(rng.range(1, 12));
        const int n = s.clock.advance();
        for (int i = 0; i < n; ++i) {
            ++s.steps;
            const nnh::Vec2 goal{pick(rng), pick(rng)};
            s.point.step(nnh::approach(nnh::smooth(s.point.current, goal, 0.5f), goal, 2.0f));
        }
        sum.add(n).add(s.steps).add(s.clock.alpha()).add(s.point.current).add(s.point.at(s.clock.alpha()));
        break;
    }
    case 8: {
        const float previous = pick(rng);
        const float current = pick(rng);
        sum.add(nnh::blend(previous, current, rng.unit()));
        break;
    }
    case 9: { // the 3D forms
        const nnh::Vec3 goal{pick(rng), pick(rng), pick(rng)};
        s.point3.step(nnh::approach(nnh::smooth(s.point3.current, goal, 0.3f), goal, 4.0f));
        sum.add(s.point3.current).add(s.point3.at(rng.unit()));
        break;
    }
    case 10: {
        const nnh::Vec3 axis{pick(rng) + 600.0f, pick(rng), pick(rng)}; // never the zero vector
        s.turn.step(nnh::quat_axis_angle(axis, rng.range(-3.0f, 3.0f)));
        sum.add(s.turn.current).add(s.turn.at(rng.unit()));
        break;
    }
    default: { // a checksum inside the checksum: bytes and the print
        const std::uint32_t word = rng.next();
        nnh::Checksum inner;
        inner.add_bytes(&word, 0); // nothing
        inner.add(word).add(static_cast<std::int16_t>(word)).add(static_cast<std::uint64_t>(word) << 20u);
        sum.add_bytes(nnh::hex8(inner.value()).text, 8);
        break;
    }
    }
}

} // namespace

std::uint32_t determinism_self_check(int operations) {
    State s;
    nnh::Checksum sum;
    for (int i = 0; i < operations; ++i) one_operation(s, sum);
    sum.add(s.rng.state).add(s.steps).add(s.value).add(s.angle);
    return sum.value();
}
