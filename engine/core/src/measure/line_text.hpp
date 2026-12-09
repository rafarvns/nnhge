#pragma once
// Shared by the meter's and the probe's lines (meter_line.cpp, headroom_line.cpp): milliseconds as text and the
// truncation to kMeterLineChars. Pure and integer-only; headroom_line.cpp is compiled into the nnh tool too.

#include <cstddef>
#include <cstdio>

#include "nnh/profile.hpp"

namespace nnh::detail {

/// Milliseconds with `decimals` (1 or 2) digits, rounded half up: "17.4", "0.25".
inline void ms_text(char* out, std::size_t size, Duration d, int decimals) {
    const std::int64_t unit = decimals == 2 ? 10'000 : 100'000;
    const std::int64_t scale = decimals == 2 ? 100 : 10;
    const std::int64_t v = d.ns < 0 ? 0 : (d.ns + unit / 2) / unit;
    std::snprintf(out, size, decimals == 2 ? "%lld.%02lld" : "%lld.%lld", static_cast<long long>(v / scale),
                  static_cast<long long>(v % scale));
}

/// The length of a line snprintf wrote (its return value), cut to the buffer and to kMeterLineChars.
inline int line_finish(char* out, std::size_t size, int written) {
    if (size == 0) return 0;
    const int cap = static_cast<int>(size < profile::kMeterLineChars ? size : profile::kMeterLineChars) - 1;
    if (written < 0) written = 0;
    if (written > cap) {
        written = cap;
        out[cap] = '\0';
    }
    return written;
}

} // namespace nnh::detail
