#pragma once
// The headroom probe's engine side (spec 038): what the remote session needs (remote/remote_probe.cpp).

#include "nnh/profile.hpp"

namespace nnh::detail {

/// A probe runs (its present hook is set).
bool probe_running();

/// Called once when a probe ends (done, inconclusive or cancelled), when set: the remote session's record.
extern void (*g_probe_finished)(const profile::HeadroomResult& result);

} // namespace nnh::detail
