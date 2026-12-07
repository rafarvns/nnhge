// PC platform only (spec 037 FR-13, Q1; T6.2): NNH_SIM_SUBNORMALS=flush makes the simulator treat subnormal floats as
// zero, in every flavor; =keep keeps the host's behaviour; without the variable the platform's default applies (keep
// for now: plan 037, "AC-8 report"); shutdown() restores the caller's mode. Linked into nnh_conformance_pc.

#include "nnh/platform/app.hpp"
#include "nnh/platform/float_env.hpp"
#include "test.hpp"

#include <cstdlib>

namespace platform = nnh::platform;

namespace {

float product(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x * y;
    return z;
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

NNH_TEST(simulator_flushes_when_asked) {
    if (!platform::float_flush_supported()) return;
    const std::uint32_t outer = platform::float_flush_set(false);
    nnh::AppConfig config;
    config.title = "conformance";
    set_env("NNH_SIM_SUBNORMALS", "flush");
    CHECK(platform::init(config));
    CHECK(platform::float_flushing());
    CHECK(product(1e-20f, 1e-20f) == 0.0f);
    CHECK(platform::float_subnormal_warning() == platform::SubnormalWarning::Once);
    platform::shutdown();
    CHECK(!platform::float_flushing()); // restored
    set_env("NNH_SIM_SUBNORMALS", "");
    platform::float_flush_restore(outer);
}

NNH_TEST(simulator_keeps_when_asked) {
    if (!platform::float_flush_supported()) return;
    const std::uint32_t outer = platform::float_flush_set(true);
    nnh::AppConfig config;
    config.title = "conformance";
    set_env("NNH_SIM_SUBNORMALS", "keep");
    set_env("NNH_SIM_SUBNORMAL_WARN", "all");
    CHECK(platform::init(config));
    CHECK(!platform::float_flushing());
    CHECK(product(1e-20f, 1e-20f) != 0.0f);
    CHECK(platform::float_subnormal_warning() == platform::SubnormalWarning::All);
    platform::shutdown();
    CHECK(platform::float_flushing()); // restored: the caller's own mode
    set_env("NNH_SIM_SUBNORMAL_WARN", "off");
    CHECK(platform::init(config));
    CHECK(platform::float_subnormal_warning() == platform::SubnormalWarning::Off);
    platform::shutdown();
    set_env("NNH_SIM_SUBNORMALS", "");
    set_env("NNH_SIM_SUBNORMAL_WARN", "");
    platform::float_flush_restore(outer);
}

NNH_TEST(simulator_default_keeps_for_now) {
    // The default of every PC preset is one constant in float_env_pc.cpp. It is "keep" until the maintainer has seen
    // the tests whose results change with the mode on (plan 037, "AC-8 report"); this test changes with it.
    if (!platform::float_flush_supported()) return;
    const std::uint32_t outer = platform::float_flush_set(true);
    nnh::AppConfig config;
    config.title = "conformance";
    set_env("NNH_SIM_SUBNORMALS", "");
    CHECK(platform::init(config));
    CHECK(!platform::float_flushing());
    CHECK(platform::float_subnormal_warning() == platform::SubnormalWarning::Once); // the watch is on either way
    platform::shutdown();
    CHECK(platform::float_flushing());
    platform::float_flush_restore(outer);
}
