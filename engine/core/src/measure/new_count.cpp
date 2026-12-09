// The operator new count (new_count.hpp; nnh/profile.hpp note_new, counting_new, new_calls). Plain counters: games
// call new from their main thread (constitution V), and a lost increment from another thread only blurs a debug number.

#include "measure/new_count.hpp"

#include <cstdint>

#include "nnh/profile.hpp"

namespace nnh {
namespace {

// Constant-initialised: note_new() may run before main(), from static constructors that call new.
std::uint64_t g_total = 0;
std::uint64_t g_at_frame = 0;
std::uint32_t g_last_frame = 0;
bool g_enabled = false;

} // namespace

void detail::new_count_frame() {
    const std::uint64_t n = g_total - g_at_frame;
    g_last_frame = n > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<std::uint32_t>(n);
    g_at_frame = g_total;
}

void detail::new_count_enable() { g_enabled = true; }

namespace profile::detail::measure_api {

void note_new() {
    ++g_total;
    g_enabled = true;
}
bool counting_new() { return g_enabled; }
std::uint32_t new_calls_last_frame() { return g_last_frame; }
std::uint64_t new_calls() { return g_total; }

} // namespace profile::detail::measure_api
} // namespace nnh
