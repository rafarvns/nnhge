#pragma once
// The host CPU's floating-point mode (spec 037, D59), shared by the pc and fake platforms: flush-to-zero and
// denormals-are-zero in x86's MXCSR, and its sticky underflow and denormal-operand flags. On any other host the mode is
// unsupported: set and restore do nothing and the flags read 0 (ARM64 hosts are part B of spec 037).

#include <cstdint>

namespace nnh::platform::shared {

bool host_float_flush_supported();
bool host_float_flushing();
std::uint32_t host_float_flush_set(bool flush); ///< @return a token for host_float_flush_restore()
void host_float_flush_restore(std::uint32_t token);
std::uint32_t host_float_flags_take(); ///< platform::FloatFlag bits since the last call, then cleared

} // namespace nnh::platform::shared
