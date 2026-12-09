// floats::FlushScope (spec 037 FR-14, AC-6; T6.1): a host test without nnh::init() turns the console's float mode on
// for a scope and gets the previous one back; scopes nest.

#include "nnh/app.hpp"
#include "nnh/floats.hpp"
#include "test.hpp"

#include <cmath>

namespace floats = nnh::floats;

namespace {

float product(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x * y;
    return z;
}

} // namespace

NNH_TEST(flush_scope_on_and_restored) {
    nnh::shutdown(); // no engine: the scope must work without nnh::init()
    if (!floats::flush_supported()) {
        const floats::FlushScope scope; // compiles and changes nothing
        CHECK(!floats::flushing());
        return;
    }
    const floats::FlushScope keep{false}; // a known start, whatever the runner's mode is
    CHECK(!floats::flushing());
    CHECK(std::fpclassify(product(1e-20f, 1e-20f)) == FP_SUBNORMAL);
    {
        const floats::FlushScope like_the_console;
        CHECK(floats::flushing());
        CHECK(product(1e-20f, 1e-20f) == 0.0f);
    }
    CHECK(!floats::flushing());
    CHECK(std::fpclassify(product(1e-20f, 1e-20f)) == FP_SUBNORMAL);
}

NNH_TEST(flush_scope_nested) {
    if (!floats::flush_supported()) return;
    const floats::FlushScope outer{true};
    CHECK(floats::flushing());
    {
        const floats::FlushScope off{false};
        CHECK(!floats::flushing());
        {
            const floats::FlushScope on{true};
            CHECK(floats::flushing());
            {
                const floats::FlushScope again{true};
                CHECK(floats::flushing());
            }
            CHECK(floats::flushing());
        }
        CHECK(!floats::flushing());
    }
    CHECK(floats::flushing());
}

NNH_TEST(compile_time_floats_ignore_the_mode) {
    // What the compiler folds is not flushed, on any system: this constant is a subnormal on the PC and on the 3DS
    // alike. Arithmetic reads it as zero while flushing; a checksum of its bits does not (docs/guides/determinism.md).
    constexpr float folded = 1e-20f * 1e-20f;
    static_assert(folded != 0.0f);
    if (!floats::flush_supported()) return;
    const floats::FlushScope like_the_console;
    volatile float v = folded;
    volatile float doubled = v + v;
    CHECK(doubled == 0.0f);
}
