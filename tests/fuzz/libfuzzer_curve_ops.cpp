// libFuzzer entry for curves and cursors (spec 042; built with -DNNH_BUILD_FUZZERS=ON and clang).
#include "fuzz_curve_ops.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return nnh::fuzz::curve_ops_target(data, size);
}
