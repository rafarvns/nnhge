#pragma once
// PC platform: the simulator's floating-point mode (spec 037, D59). init() applies it to the calling thread and
// shutdown() restores what was there.

namespace nnh::platform::pc {

/// Reads NNH_SIM_SUBNORMALS and NNH_SIM_SUBNORMAL_WARN and applies the mode (`flush`: subnormals are zero, as on the
/// 3DS; `keep`: the host's way; neither: the default of float_env_pc.cpp). Clears the sticky flags.
void float_env_apply();
/// Puts back the mode float_env_apply() found.
void float_env_restore();

} // namespace nnh::platform::pc
