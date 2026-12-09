// Fake platform: manual clock, moved by tests (and, when asked, by each read or each begin_frame()) (contract nnh/platform/time.hpp).

#include "fake_internal.hpp"
#include "nnh/platform/time.hpp"

namespace nnh::platform {

std::int64_t ticks_ns() {
    auto& c = platform_fake::detail::controls();
    const std::int64_t now = c.time_ns;
    c.time_ns += c.time_step_per_read; // spec 038: a busy loop on the manual clock ends
    return now;
}

} // namespace nnh::platform
