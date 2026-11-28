// The engine's version in C++ (spec 034 FR-1, FR-2, AC-1): <nnh/version.hpp> against the version the build's
// CMake read (NNH_TEST_CMAKE_VERSION_*, given to this file by tests/version.cmake), the comparable number and
// its use in #if.

#include "nnh/version.hpp"
#include "test.hpp"

#include <cstdio>
#include <cstring>

#if NNH_VERSION < NNH_VERSION_OF(0, 1, 0)
#error "the engine version is at least 0.1.0"
#endif
#if NNH_VERSION >= NNH_VERSION_OF(NNH_VERSION_MAJOR + 1, 0, 0)
#error "NNH_VERSION is below the next major"
#endif

static_assert(nnh::version().major == NNH_VERSION_MAJOR);
static_assert(nnh::version_number() == NNH_VERSION);

NNH_TEST(version_macros_equal_the_version_cmake_read) {
    CHECK(NNH_VERSION_MAJOR == NNH_TEST_CMAKE_VERSION_MAJOR);
    CHECK(NNH_VERSION_MINOR == NNH_TEST_CMAKE_VERSION_MINOR);
    CHECK(NNH_VERSION_PATCH == NNH_TEST_CMAKE_VERSION_PATCH);
    CHECK(std::strcmp(NNH_VERSION_STRING, NNH_TEST_CMAKE_VERSION_STRING) == 0);
    CHECK(std::strcmp(NNH_VERSION_LABEL, NNH_TEST_CMAKE_VERSION_LABEL) == 0);
}

NNH_TEST(version_functions_return_the_macros) {
    constexpr nnh::Version v = nnh::version();
    CHECK(v.major == NNH_VERSION_MAJOR);
    CHECK(v.minor == NNH_VERSION_MINOR);
    CHECK(v.patch == NNH_VERSION_PATCH);
    CHECK(std::strcmp(v.label, NNH_VERSION_LABEL) == 0);
    CHECK(std::strcmp(nnh::version_string(), NNH_VERSION_STRING) == 0);
    CHECK(nnh::version_number() == NNH_VERSION);
}

NNH_TEST(version_number_orders_major_then_minor_then_patch) {
    CHECK(NNH_VERSION_OF(1, 2, 3) == 1002003);
    CHECK(NNH_VERSION_OF(1, 999, 999) < NNH_VERSION_OF(2, 0, 0));
    CHECK(NNH_VERSION_OF(1, 2, 999) < NNH_VERSION_OF(1, 3, 0));
    CHECK(NNH_VERSION_OF(999, 999, 999) == 999999999); // fits an int on every target
    CHECK(NNH_VERSION == NNH_VERSION_OF(NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH));
}

NNH_TEST(version_at_least_compares_the_numbers_and_ignores_the_label) {
    CHECK(nnh::version_at_least(NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH));
    CHECK(nnh::version_at_least(0, 0, 0));
    CHECK(!nnh::version_at_least(NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH + 1));
    CHECK(!nnh::version_at_least(NNH_VERSION_MAJOR, NNH_VERSION_MINOR + 1, 0));
    CHECK(!nnh::version_at_least(NNH_VERSION_MAJOR + 1, 0, 0));
    CHECK(nnh::version_at_least(0, NNH_VERSION_MINOR, NNH_VERSION_PATCH));
}

NNH_TEST(version_string_is_the_parts_then_the_label) {
    char expected[48];
    std::snprintf(expected, sizeof expected, "%d.%d.%d%s%s", NNH_VERSION_MAJOR, NNH_VERSION_MINOR,
                  NNH_VERSION_PATCH, NNH_VERSION_LABEL[0] != '\0' ? "-" : "", NNH_VERSION_LABEL);
    CHECK(std::strcmp(nnh::version_string(), expected) == 0);
}
