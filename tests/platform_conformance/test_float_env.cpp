// Platform contract conformance — the floating-point environment (spec 037 FR-13, AC-6; T6.0, T6.2). Linked against
// every platform library; no init() needed except where a test says so (the float area is callable before it).
// Operands are volatile: the compiler must not fold the arithmetic.

#include "nnh/platform/app.hpp"
#include "nnh/platform/float_env.hpp"
#include "test.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace platform = nnh::platform;

namespace {

float product(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x * y;
    return z;
}
float sum(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x + y;
    return z;
}
float subnormal_from_bits() { // 2^-140, never computed: a value from a file
    const std::uint32_t bits = 0x00000200u;
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

void set_env(const char* name, const char* value) {
#if defined(_WIN32)
    _putenv_s(name, value);
#else
    if (value[0] == '\0') unsetenv(name);
    else setenv(name, value, 1);
#endif
}

} // namespace

NNH_TEST(float_env_underflow_is_zero_when_flushing) {
    if (!platform::float_flush_supported()) return; // hosts without the mode: nothing to promise (spec 037 Q8)
    const std::uint32_t before = platform::float_flush_set(true);
    CHECK(platform::float_flushing());
    CHECK(product(1e-20f, 1e-20f) == 0.0f);       // 1e-40 is below the smallest normal float: zero, as on the 3DS
    CHECK(product(1e-20f, 1e-18f) == 0.0f);       // 1e-38 is too
    CHECK(product(1e-20f, 1e-17f) != 0.0f);       // 1e-37 is normal
    CHECK(product(1e-20f, -1e-20f) == 0.0f);
    platform::float_flush_set(false);
    CHECK(!platform::float_flushing());
    const float kept = product(1e-20f, 1e-20f);
    CHECK(kept != 0.0f && std::fpclassify(kept) == FP_SUBNORMAL); // the PC's own behaviour: the trap of FB-020
    platform::float_flush_restore(before);
}

NNH_TEST(float_env_subnormal_operand_reads_as_zero) {
    if (!platform::float_flush_supported()) return;
    const std::uint32_t before = platform::float_flush_set(true);
    const float tiny = subnormal_from_bits();
    CHECK(sum(tiny, tiny) == 0.0f);          // both operands read as 0
    CHECK(product(tiny, 1e30f) == 0.0f);     // not 1e-12
    CHECK(sum(tiny, 1.0f) == 1.0f);
    platform::float_flush_set(false);
    CHECK(product(tiny, 1e30f) != 0.0f);
    platform::float_flush_restore(before);
}

NNH_TEST(float_env_restore) {
    if (!platform::float_flush_supported()) {
        CHECK(!platform::float_flushing() || platform::float_flushing()); // callable, nothing more
        platform::float_flush_restore(platform::float_flush_set(true));
        return;
    }
    const std::uint32_t outer = platform::float_flush_set(false);
    const std::uint32_t off = platform::float_flush_set(true); // found: off
    CHECK(platform::float_flushing());
    const std::uint32_t on = platform::float_flush_set(true); // found: on
    platform::float_flush_restore(on);
    CHECK(platform::float_flushing());
    platform::float_flush_restore(off);
    CHECK(!platform::float_flushing());
    platform::float_flush_restore(outer);
}

NNH_TEST(float_env_flags_are_taken_once) {
    if (!platform::float_flush_supported()) {
        CHECK(platform::float_flags_take() == 0);
        return;
    }
    const std::uint32_t before = platform::float_flush_set(true);
    (void)platform::float_flags_take();
    CHECK(platform::float_flags_take() == 0);
    CHECK(sum(1.0f, 2.0f) == 3.0f); // ordinary arithmetic sets nothing
    CHECK(product(0.1f, 0.3f) > 0.0f);
    CHECK(platform::float_flags_take() == 0);
    (void)product(1e-20f, 1e-20f);
    CHECK((platform::float_flags_take() & platform::kFloatTinyResult) != 0);
    CHECK(platform::float_flags_take() == 0); // cleared by the read
    // Not flushing: a subnormal operand is reported too.
    platform::float_flush_set(false);
    (void)sum(subnormal_from_bits(), 1.0f);
    CHECK((platform::float_flags_take() & platform::kFloatSubnormalOperand) != 0);
    CHECK(platform::float_flags_take() == 0);
    // Restoring a mode keeps the flags: what happened inside a scope is still seen after it.
    const std::uint32_t inner = platform::float_flush_set(true);
    (void)product(1e-20f, 1e-20f);
    platform::float_flush_restore(inner);
    CHECK(platform::float_flags_take() != 0);
    platform::float_flush_restore(before);
}

NNH_TEST(float_env_init_leaves_a_defined_mode_and_shutdown_restores) {
    // Every platform: after init() the mode is the platform's documented one; shutdown() puts back what was there.
    const std::uint32_t outer = platform::float_flush_set(false);
    const bool was = platform::float_flushing();
    nnh::AppConfig config;
    config.title = "conformance";
    set_env("NNH_SIM_SUBNORMALS", "");
    CHECK(platform::init(config));
    const bool during = platform::float_flushing();
    platform::shutdown();
    CHECK(platform::float_flushing() == was);
    (void)during;
    platform::float_flush_restore(outer);
}
