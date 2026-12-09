// Compile check (spec 037 FR-7, AC-4): a struct without a feed function cannot be folded whole. With -DNNH_EXPECT_OK
// the same struct gets its feed function and the file compiles; without it, the build stops with the feed message.

#include "nnh/checksum.hpp"

namespace game {

struct Padded {
    bool alive = true; // three padding bytes follow
    float x = 0;
};

#if defined(NNH_EXPECT_OK)
constexpr void nnh_checksum_feed(nnh::Checksum& c, const Padded& p) { c.add(p.alive).add(p.x); }
#endif

} // namespace game

std::uint32_t sum_of(const game::Padded& p) {
    nnh::Checksum c;
    c.add(p);
    return c.value();
}
