// ctest version_glibc_macros (spec 034 plan "Public API", Linux): glibc's old major()/minor() function-like macros from
// <sys/types.h> (<sys/sysmacros.h>) included first do not break nnh::Version's members.
#include <sys/types.h>
#if __has_include(<sys/sysmacros.h>)
#include <sys/sysmacros.h>
#endif

#include <nnh/version.hpp>

int main() {
    constexpr nnh::Version v = nnh::version();
    return v.major + v.minor + v.patch >= 0 ? 0 : 1;
}
