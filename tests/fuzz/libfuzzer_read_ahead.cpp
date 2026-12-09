// libFuzzer entry for the read-ahead ring (D75; built with -DNNH_BUILD_FUZZERS=ON and clang).
#include "fuzz_read_ahead.hpp"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return nnh::fuzz::read_ahead_target(data, size);
}
