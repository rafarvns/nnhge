// FlushScope and the mode queries (nnh/floats.hpp, spec 037 FR-14) over the platform contract. Usable without
// nnh::init(): the contract's float area is the one callable before it.

#include "nnh/floats.hpp"
#include "nnh/platform/float_env.hpp"

namespace nnh::floats {

bool flush_supported() { return platform::float_flush_supported(); }

bool flushing() { return platform::float_flushing(); }

FlushScope::FlushScope(bool flush) : previous_(platform::float_flush_set(flush)) {}

FlushScope::~FlushScope() { platform::float_flush_restore(previous_); }

} // namespace nnh::floats
