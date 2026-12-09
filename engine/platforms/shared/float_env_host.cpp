// The host CPU's floating-point mode (float_env_host.hpp). x86 with SSE math (every x86-64 build; 32-bit builds with
// -mfpmath=sse): MXCSR bit 15 = flush-to-zero (a tiny result becomes 0), bit 6 = denormals-are-zero (a subnormal
// operand reads as 0); sticky flags bit 4 = underflow, bit 1 = denormal operand. This is what the 3DS's FPSCR
// flush-to-zero bit does there (plan 037, "What the 3DS does").

#include "float_env_host.hpp"

#include "nnh/platform/float_env.hpp"

#if defined(__x86_64__) || defined(_M_X64) || defined(__SSE2_MATH__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define NNH_HOST_HAS_MXCSR 1
#include <xmmintrin.h>
#else
#define NNH_HOST_HAS_MXCSR 0
#endif

namespace nnh::platform::shared {

#if NNH_HOST_HAS_MXCSR

namespace {
constexpr unsigned kFlushToZero = 1u << 15;
constexpr unsigned kDenormalsAreZero = 1u << 6;
constexpr unsigned kModeBits = kFlushToZero | kDenormalsAreZero;
constexpr unsigned kUnderflowFlag = 1u << 4;
constexpr unsigned kDenormalFlag = 1u << 1;
} // namespace

bool host_float_flush_supported() { return true; }

bool host_float_flushing() { return (_mm_getcsr() & kModeBits) == kModeBits; }

std::uint32_t host_float_flush_set(bool flush) {
    const unsigned csr = _mm_getcsr();
    _mm_setcsr(flush ? (csr | kModeBits) : (csr & ~kModeBits));
    return csr & kModeBits;
}

void host_float_flush_restore(std::uint32_t token) { _mm_setcsr((_mm_getcsr() & ~kModeBits) | (token & kModeBits)); }

std::uint32_t host_float_flags_take() {
    const unsigned csr = _mm_getcsr();
    const unsigned seen = csr & (kUnderflowFlag | kDenormalFlag);
    if (seen == 0) return 0;
    _mm_setcsr(csr & ~(kUnderflowFlag | kDenormalFlag));
    std::uint32_t flags = 0;
    if ((seen & kUnderflowFlag) != 0) flags |= kFloatTinyResult;
    if ((seen & kDenormalFlag) != 0) flags |= kFloatSubnormalOperand;
    return flags;
}

#else

bool host_float_flush_supported() { return false; }
bool host_float_flushing() { return false; }
std::uint32_t host_float_flush_set(bool) { return 0; }
void host_float_flush_restore(std::uint32_t) {}
std::uint32_t host_float_flags_take() { return 0; }

#endif

} // namespace nnh::platform::shared
