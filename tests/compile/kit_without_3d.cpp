// Compile check (spec 037 FR-5, AC-5): the kit's headers other than <nnh/logic3d.hpp> never bring the 3D math header.
// This file uses one thing of each, then defines its own nnh::Vec3, nnh::Quat and nnh::Transform3D: a redefinition
// error if any of them included <nnh/math3d.hpp>. Built with the tests (an object library).

#include "nnh/checksum.hpp"
#include "nnh/floats.hpp"
#include "nnh/random.hpp"
#include "nnh/smooth.hpp"
#include "nnh/step_clock.hpp"

namespace nnh {
struct Vec3 {};
struct Quat {};
struct Transform3D {};
} // namespace nnh

namespace kit_without_3d {

std::uint32_t use_everything() {
    nnh::Random rng{1};
    nnh::StepClock clock{3, 10};
    nnh::Stepped<nnh::Vec2> position;
    const nnh::floats::FlushScope flush;
    nnh::Checksum sum;
    for (int frame = 0; frame < 10; ++frame) {
        for (int n = clock.advance(); n > 0; --n) {
            const nnh::Vec2 target{rng.range(0.0f, 100.0f), nnh::hash_unit(7, static_cast<std::uint32_t>(frame))};
            position.step(nnh::smooth(position.current, target, 0.2f));
        }
        sum.add(position.at(clock.alpha())).add(nnh::approach(1.0f, 2.0f, 0.5f)).add(nnh::floats::take_subnormal());
    }
    return sum.value();
}

} // namespace kit_without_3d
