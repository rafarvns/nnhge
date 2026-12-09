// The test run's float mode (spec 037 FR-16, Q1): with NNH_SIM_SUBNORMALS=flush the tests run with subnormal floats
// treated as zero, as the 3DS does, and without the variable too (kFlushByDefault); with =keep they stay. Listed
// in the test executables that link a platform library (the mode is set through the contract); the runner prints the
// mode at the end of its summary line.

#include <cstdlib>
#include <cstring>

#include "nnh/platform/float_env.hpp"
#include "test.hpp"

namespace {

/// The same default as the simulator's (engine/platforms/pc/src/float_env_pc.cpp): flush, as the 3DS does (decision
/// B0, 2026-12-09). Tests that state a fact of the PC's floats run under nnh::floats::FlushScope{false}.
constexpr bool kFlushByDefault = true;

const char* apply_float_mode() {
    const char* value = std::getenv("NNH_SIM_SUBNORMALS");
    const bool asked_flush = value != nullptr && std::strcmp(value, "flush") == 0;
    const bool asked_keep = value != nullptr && std::strcmp(value, "keep") == 0;
    const bool flush = asked_flush || (kFlushByDefault && !asked_keep);
    if (!nnh::platform::float_flush_supported()) return "kept: this host cannot flush";
    (void)nnh::platform::float_flush_set(flush);
    return flush ? "flushed" : "kept";
}

const nnh::test::RunMode g_float_mode{apply_float_mode};

} // namespace
