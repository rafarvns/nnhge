// The calibrated busy load (nnh/profile.hpp busy(), spec 038 FR-7): spins on the platform clock, so it spends the same
// time on every CPU (no loop count to calibrate per model). Debug/Development; Release reaches none of it.

#include "measure/busy.hpp"

#include "nnh/assert.hpp"
#include "nnh/platform/time.hpp"
#include "nnh/profile.hpp"

namespace nnh::detail {

std::int64_t busy_for(std::int64_t ns) {
    const std::int64_t start = platform::ticks_ns();
    if (ns <= 0) return 0;
    std::int64_t now = start;
    std::int64_t last = start;
    int still = 0;
    while (now - start < ns) {
        now = platform::ticks_ns();
        // A clock that stopped (a test's manual clock) must not hang the game: give up after a million equal reads.
        if (now == last) {
            if (++still > 1'000'000) break;
        } else {
            still = 0;
            last = now;
        }
    }
    return now - start;
}

} // namespace nnh::detail

void nnh::profile::detail::measure_api::busy(Duration time) {
    NNH_ASSERT(time.ns <= Duration::from_ms(100).ns, "busy(): at most 100 ms");
    if (time.ns > Duration::from_ms(100).ns) time = Duration::from_ms(100);
    nnh::detail::busy_for(time.ns);
}
