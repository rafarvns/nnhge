// PC platform: the floating-point environment (nnh/platform/float_env.hpp, spec 037 D59). The simulator can treat
// subnormal floats as zero, as the 3DS does, so a result that differs on the console differs here too.
//
// Developer environment variables (see docs/api/simulator.md):
//   NNH_SIM_SUBNORMALS=flush|keep    subnormals are zero, as on the 3DS, or stay (the host's way) for this run;
//                                    default: kFlushByDefault below
//   NNH_SIM_SUBNORMAL_WARN=all|off   warn about every frame that met a subnormal, or never; default: the first one
//                                    (Debug/Development only)

#include "float_env_pc.hpp"

#include <cstdlib>
#include <cstring>

#include "float_env_host.hpp"
#include "nnh/platform/float_env.hpp"

namespace nnh::platform {
namespace {

/// The default of every PC preset (spec 037 Q1): one constant. It is `false` ("keep") for now: the measurement the
/// spec asked for (FR-16, plan 037 "AC-8 report") found three engine unit tests whose results change with the mode
/// on, so the default waits for the maintainer; NNH_SIM_SUBNORMALS=flush turns the mode on for a run.
constexpr bool kFlushByDefault = false;

SubnormalWarning g_policy = SubnormalWarning::Once;
std::uint32_t g_previous_mode = 0;
bool g_applied = false;

bool env_is(const char* name, const char* value) {
    const char* text = std::getenv(name);
    return text != nullptr && std::strcmp(text, value) == 0;
}

} // namespace

void pc::float_env_apply() {
    const bool flush =
        env_is("NNH_SIM_SUBNORMALS", "flush") || (kFlushByDefault && !env_is("NNH_SIM_SUBNORMALS", "keep"));
    g_policy = env_is("NNH_SIM_SUBNORMAL_WARN", "all")   ? SubnormalWarning::All
               : env_is("NNH_SIM_SUBNORMAL_WARN", "off") ? SubnormalWarning::Off
                                                         : SubnormalWarning::Once;
    g_previous_mode = shared::host_float_flush_set(flush);
    g_applied = true;
    (void)shared::host_float_flags_take(); // what happened before the game started is not the game's
}

void pc::float_env_restore() {
    if (!g_applied) return;
    shared::host_float_flush_restore(g_previous_mode);
    g_applied = false;
}

bool float_flush_supported() { return shared::host_float_flush_supported(); }
bool float_flushing() { return shared::host_float_flushing(); }
std::uint32_t float_flush_set(bool flush) { return shared::host_float_flush_set(flush); }
void float_flush_restore(std::uint32_t token) { shared::host_float_flush_restore(token); }
std::uint32_t float_flags_take() { return shared::host_float_flags_take(); }
SubnormalWarning float_subnormal_warning() { return g_policy; }

} // namespace nnh::platform
