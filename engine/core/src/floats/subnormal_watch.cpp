// The subnormal watch (subnormal_watch.hpp) and the public queries behind nnh/floats.hpp.

#include "floats/subnormal_watch.hpp"

#include "log/engine_channels.hpp"
#include "nnh/floats.hpp"
#include "nnh/log.hpp"
#include "nnh/platform/float_env.hpp"

namespace nnh {
namespace {

floats::SubnormalStats g_stats;
std::uint32_t g_kept_flags = 0; // game code inside nnh::frame(), waiting for the frame's count
bool g_unread = false;          // something happened that take_subnormal() has not answered yet
bool g_warned = false;

std::uint32_t take() {
    const std::uint32_t flags = platform::float_flags_take();
    if (flags != 0) g_unread = true;
    return flags;
}

void warn(std::uint64_t frame, std::uint32_t flags) {
    const auto number = static_cast<unsigned long long>(frame);
    if ((flags & platform::kFloatTinyResult) != 0 && platform::float_flushing()) {
        NNH_LOG_WARN(app, "frame %llu: a float result was too small for the 3DS and became 0 (see "
                          "docs/guides/determinism.md)", number);
    } else {
        NNH_LOG_WARN(app, "frame %llu: a float was too small for the 3DS, which reads it as 0 (a subnormal; see "
                          "docs/guides/determinism.md)", number);
    }
}

} // namespace

void detail::subnormal_watch_reset() {
    g_stats = {};
    g_kept_flags = 0;
    g_unread = false;
    g_warned = false;
    (void)platform::float_flags_take();
    if (platform::float_subnormal_warning() != platform::SubnormalWarning::Off && !platform::float_flush_supported()) {
        NNH_LOG_WARN(app, "this host cannot treat tiny floats as the 3DS does (they stay subnormal here): results near "
                          "1e-38 may differ on the console (see docs/guides/determinism.md)");
    }
}

void detail::subnormal_watch_frame(std::uint64_t ended_frame) {
    const std::uint32_t flags = take() | g_kept_flags;
    g_kept_flags = 0;
    if (flags == 0) return;
    const platform::SubnormalWarning policy = platform::float_subnormal_warning();
    if (policy == platform::SubnormalWarning::Off) return;
    if (g_stats.frames == 0) g_stats.first_frame = ended_frame;
    g_stats.last_frame = ended_frame;
    ++g_stats.frames;
    if (policy == platform::SubnormalWarning::All || !g_warned) warn(ended_frame, flags);
    g_warned = true;
}

void detail::subnormal_watch_drop() { (void)platform::float_flags_take(); }

void detail::subnormal_watch_keep() { g_kept_flags |= take(); }

floats::SubnormalStats floats::detail::subnormal_stats() { return g_stats; }

bool floats::detail::take_subnormal() {
    g_kept_flags |= take(); // the frame's count still sees it
    const bool seen = g_unread;
    g_unread = false;
    return seen;
}

} // namespace nnh
