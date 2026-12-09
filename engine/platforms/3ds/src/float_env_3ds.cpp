// 3DS platform: the floating-point environment (nnh/platform/float_env.hpp, spec 037 D59). libctru starts every thread
// with FPSCR = 0x03000000: flush-to-zero and default NaN on, round to nearest, no traps (plan 037, "What the 3DS
// does"). So the mode is always on and there is nothing to set or restore.
//
// The sticky flags: FPSCR's cumulative bits UFC (bit 3, a result was flushed) and IDC (bit 7, a subnormal input was
// read as zero) are read and cleared here, but the watch stays off (the policy below) until the console probe
// (examples/determinism/tests/probe.nnhs, its `probe: flags seen` line) has shown that they behave as documented
// under flush-to-zero: part B of spec 037. Until then only nnh::floats::take_subnormal() sees them.

#include "nnh/platform/float_env.hpp"

#include <cstdint>

namespace nnh::platform {
namespace {

constexpr std::uint32_t kUnderflowCumulative = 1u << 3;
constexpr std::uint32_t kInputDenormalCumulative = 1u << 7;

} // namespace

bool float_flush_supported() { return true; }
bool float_flushing() { return true; }
std::uint32_t float_flush_set(bool) { return 0; }
void float_flush_restore(std::uint32_t) {}

std::uint32_t float_flags_take() {
    std::uint32_t fpscr;
    __asm__ volatile("vmrs %0, fpscr" : "=r"(fpscr));
    const std::uint32_t seen = fpscr & (kUnderflowCumulative | kInputDenormalCumulative);
    if (seen == 0) return 0;
    const std::uint32_t cleared = fpscr & ~seen; // the mode bits are written back unchanged
    __asm__ volatile("vmsr fpscr, %0" : : "r"(cleared));
    std::uint32_t flags = 0;
    if ((seen & kUnderflowCumulative) != 0) flags |= kFloatTinyResult;
    if ((seen & kInputDenormalCumulative) != 0) flags |= kFloatSubnormalOperand;
    return flags;
}

SubnormalWarning float_subnormal_warning() { return SubnormalWarning::Off; }

} // namespace nnh::platform
