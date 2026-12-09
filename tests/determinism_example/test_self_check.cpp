// The determinism example's self-check (spec 037 T7.2, AC-9, FR-3): its golden on every host compiler, with
// subnormals flushed and kept; fewer operations give another sum (the check bites).

#include "determinism/self_check.hpp"
#include "nnh/platform/float_env.hpp"
#include "test.hpp"

NNH_TEST(determinism_self_check_golden) {
    CHECK(determinism_self_check() == kDeterminismGolden);
    CHECK(determinism_self_check(99999) != kDeterminismGolden);
    CHECK(determinism_self_check(1000) == determinism_self_check(1000));
}

NNH_TEST(determinism_self_check_same_flushed_and_kept) {
    if (!nnh::platform::float_flush_supported()) return;
    const std::uint32_t before = nnh::platform::float_flush_set(true);
    (void)nnh::platform::float_flags_take();
    const std::uint32_t flushed = determinism_self_check();
    CHECK(nnh::platform::float_flags_take() == 0); // no step of it met a subnormal
    nnh::platform::float_flush_set(false);
    const std::uint32_t kept = determinism_self_check();
    CHECK(nnh::platform::float_flags_take() == 0);
    nnh::platform::float_flush_restore(before);
    CHECK(flushed == kept);
    CHECK(flushed == kDeterminismGolden);
}
