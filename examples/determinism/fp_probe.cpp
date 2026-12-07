// The float probe (see fp_probe.hpp).

#include "fp_probe.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include <nnh/floats.hpp>
#include <nnh/log.hpp>

NNH_LOG_CHANNEL_EXTERN(example);

namespace {

float from_bits(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}
unsigned bits_of(float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    return static_cast<unsigned>(u);
}
float mul(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x * y;
    return z;
}
float add(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x + y;
    return z;
}
float div(float a, float b) {
    volatile float x = a, y = b;
    volatile float z = x / y;
    return z;
}

} // namespace

void FpProbe::line(const char* name, float value) {
    if (count_ < kMaxLines) std::snprintf(lines_[count_++], sizeof lines_[0], "%s %08X", name, bits_of(value));
}

void FpProbe::start() {
    count_ = 0;
    next_ = 0;
    (void)nnh::floats::take_subnormal();
    // The promise (plan 037, "What the 3DS does"): a result too small to be normal is zero.
    line("tiny product", mul(1e-20f, 1e-20f));
    // The sign of that zero: x86 keeps the sign of the exact result (80000000).
    line("tiny negative product", mul(1e-20f, -1e-20f));
    // (1 + 2^-23)/2 x (1 - 2^-23) x 2^-125 is 2^-126 x (1 - 2^-46): just below the smallest normal float, and rounds
    // up to it. x86 judges "too small" after rounding; ARM before.
    line("rounds up to the smallest normal", mul(from_bits(0x3F000001u), from_bits(0x00FFFFFEu)));
    // Exactly representable below the smallest normal float (no rounding involved): zero on both.
    line("half the largest below two normals", mul(from_bits(0x00FFFFFFu), 0.5f));
    // A subnormal operand (a constant, a value from a file) reads as zero.
    line("subnormal operand times 2^30", mul(from_bits(0x00000200u), 1073741824.0f));
    line("subnormal operand plus itself", add(from_bits(0x00000200u), from_bits(0x00000200u)));
    // NaN bits are outside the promise for good (the console answers its default NaN 7FC00000; x86 FFC00000 and
    // payloads): nnh::Checksum folds every NaN as one value.
    line("zero over zero", div(0.0f, 0.0f));
    line("nan payload plus one", add(from_bits(0x7F801234u), 1.0f));
    // The smallest normal float survives ordinary arithmetic.
    line("smallest normal times one", mul(from_bits(0x00800000u), 1.0f));
    {
        volatile double x = 1e-200, y = 1e-200;
        volatile double z = x * y;
        const double d = z;
        std::uint64_t u;
        std::memcpy(&u, &d, 8);
        if (count_ < kMaxLines) {
            std::snprintf(lines_[count_++], sizeof lines_[0], "tiny double product %08X%08X",
                          static_cast<unsigned>(u >> 32u), static_cast<unsigned>(u));
        }
    }
    // Whether the system reports it (Debug/Development): 1 on an x86 simulator; on the 3DS it tells part B of spec
    // 037 whether the status flags can be read under flush-to-zero.
    if (count_ < kMaxLines) {
        std::snprintf(lines_[count_++], sizeof lines_[0], "flags seen %d", nnh::floats::take_subnormal() ? 1 : 0);
    }
    if (count_ < kMaxLines) {
        std::snprintf(lines_[count_++], sizeof lines_[0], "flushing %d supported %d", nnh::floats::flushing() ? 1 : 0,
                      nnh::floats::flush_supported() ? 1 : 0);
    }
    if (count_ < kMaxLines) std::snprintf(lines_[count_++], sizeof lines_[0], "done");
}

void FpProbe::update() {
    if (next_ >= count_) return;
    NNH_LOG_INFO(example, "probe: %s", lines_[next_]);
    ++next_;
}
