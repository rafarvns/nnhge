// Fake platform: the floating-point environment (nnh/platform/float_env.hpp, spec 037). The mode is the host CPU's
// (shared/float_env_host.cpp), so tests see real flushing where the host has it; the warning policy and extra flags are
// set by tests (nnh/platform_fake.hpp).

#include "fake_internal.hpp"
#include "float_env_host.hpp"
#include "nnh/platform/float_env.hpp"

namespace nnh {
namespace {

platform::SubnormalWarning g_policy = platform::SubnormalWarning::Off;
std::uint32_t g_added_flags = 0;
std::uint32_t g_flags_per_begin_frame = 0;

} // namespace

void platform_fake::detail::float_env_reset() {
    g_policy = platform::SubnormalWarning::Off;
    g_added_flags = 0;
    g_flags_per_begin_frame = 0;
}

void platform_fake::detail::float_env_frame_begun() { g_added_flags |= g_flags_per_begin_frame; }

void platform_fake::set_subnormal_warning(platform::SubnormalWarning policy) { g_policy = policy; }
void platform_fake::add_float_flags(std::uint32_t flags) { g_added_flags |= flags; }
void platform_fake::set_float_flags_per_begin_frame(std::uint32_t flags) { g_flags_per_begin_frame = flags; }

bool platform::float_flush_supported() { return shared::host_float_flush_supported(); }
bool platform::float_flushing() { return shared::host_float_flushing(); }
std::uint32_t platform::float_flush_set(bool flush) { return shared::host_float_flush_set(flush); }
void platform::float_flush_restore(std::uint32_t token) { shared::host_float_flush_restore(token); }

std::uint32_t platform::float_flags_take() {
    const std::uint32_t flags = shared::host_float_flags_take() | g_added_flags;
    g_added_flags = 0;
    return flags;
}

platform::SubnormalWarning platform::float_subnormal_warning() { return g_policy; }

} // namespace nnh
