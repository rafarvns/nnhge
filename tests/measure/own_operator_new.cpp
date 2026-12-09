// A program with its own operator new (spec 038 T5.2, AC-7): it links with the engine (no COUNT_NEW), calls
// nnh::profile::note_new() from its replacement, and reads one new per frame. ctest count_new_own_operator.

#include <cstdio>
#include <cstdlib>
#include <new>

#include "nnh/app.hpp"
#include "nnh/build.hpp"
#include "nnh/profile.hpp"

namespace {
int g_mine = 0; // the game's own count, next to the engine's
} // namespace

void* operator new(std::size_t size) {
    ++g_mine;
    nnh::profile::note_new();
    void* p = std::malloc(size == 0 ? 1 : size);
    if (p == nullptr) std::abort();
    return p;
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main() {
    if (!nnh::init({.title = "own operator new"})) return 2;
    nnh::frame();
    nnh::frame();
    int bad = 0;
    for (int i = 0; i < 10; ++i) {
        int* p = new int(i);
        delete p;
        nnh::frame();
        if (nnh::profile::new_calls_last_frame() != (nnh::build::kDevToolsEnabled ? 1u : 0u)) ++bad;
    }
    nnh::shutdown();
    std::printf("own operator new: %d news, %s\n", g_mine, bad == 0 ? "PASS" : "FAIL");
    return bad == 0 ? 0 : 1;
}
