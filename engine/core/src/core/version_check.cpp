// The C++ version and the CMake version agree (spec 034 FR-3, D57): CMake read <nnh/version.hpp> before
// project() (cmake/nnh_version_read.cmake) and gives what it read to this file only
// (engine/core/CMakeLists.txt), so a parser bug or a stale include path stops every build, PC and 3DS. No
// code: an empty object file.

#include "nnh/version.hpp"

#if !defined(NNH_CMAKE_VERSION_MAJOR) || !defined(NNH_CMAKE_VERSION_MINOR) ||                                \
    !defined(NNH_CMAKE_VERSION_PATCH) || !defined(NNH_CMAKE_VERSION_STRING)
#error "NNH_CMAKE_VERSION_* are set by engine/core/CMakeLists.txt"
#endif

namespace {

constexpr bool same_text(const char* a, const char* b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static_assert(NNH_VERSION_MAJOR == NNH_CMAKE_VERSION_MAJOR,
              "<nnh/version.hpp> and CMake disagree on the major version");
static_assert(NNH_VERSION_MINOR == NNH_CMAKE_VERSION_MINOR,
              "<nnh/version.hpp> and CMake disagree on the minor version");
static_assert(NNH_VERSION_PATCH == NNH_CMAKE_VERSION_PATCH,
              "<nnh/version.hpp> and CMake disagree on the patch version");
static_assert(same_text(NNH_VERSION_STRING, NNH_CMAKE_VERSION_STRING),
              "<nnh/version.hpp> and CMake disagree on the version string");

} // namespace
