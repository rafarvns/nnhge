// The COUNT_NEW hook keeps the nothrow contract (spec 038 FR-12, review 2026-12-07): `new (std::nothrow)` that can't
// be served returns null instead of ending the program, as without the hook. Linked with nnh::count_new; ctest
// count_new_nothrow (ASAN_OPTIONS=allocator_may_return_null=1 so a sanitized malloc answers null too).

#include <cstddef>
#include <cstdio>
#include <new>

#include "nnh/build.hpp"
#include "nnh/profile.hpp"

int main() {
    volatile std::size_t ask = static_cast<std::size_t>(-1) / 2; // no system can serve it (volatile: not a constant)
    const std::size_t huge = ask;
    char* one = new (std::nothrow) char[huge];
    void* raw = ::operator new(huge, std::nothrow);
    char* fine = new (std::nothrow) char[16];
    const bool counted = !nnh::build::kDevToolsEnabled || nnh::profile::new_calls() >= 3;
    const bool pass = one == nullptr && raw == nullptr && fine != nullptr && counted;
    delete[] fine;
    std::printf("count_new nothrow: %s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
