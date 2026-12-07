#pragma once
// What the spec 035 calls share with the mixer step (mix_frame.cpp). Internal.

#include "audio/duck.hpp"

namespace nnh::detail {

/// The ducks and rules the mixer step advances (static in mix_frame.cpp).
Ducker& ducker();

} // namespace nnh::detail
