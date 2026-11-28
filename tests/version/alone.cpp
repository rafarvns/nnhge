// ctest version_header_alone (spec 034 FR-2, AC-1): <nnh/version.hpp> compiles with nothing else on the
// include path, with every warning an error, and its numbers work in #if and in constant expressions, as a
// game would use them.
#include <nnh/version.hpp>

#if NNH_VERSION >= NNH_VERSION_OF(0, 1, 0)
constexpr bool kNew = true;
#else
constexpr bool kNew = false;
#endif

static_assert(kNew == nnh::version_at_least(0, 1, 0));
static_assert(nnh::version_number() == NNH_VERSION);
static_assert(nnh::version().patch == NNH_VERSION_PATCH);

int main() {
    return nnh::version_string()[0] == '\0' ? 1 : 0;
}
