#pragma once
// The cinematic mode's internals shared by cinematic.cpp, cinematic_bars.cpp and cinematic_scene.cpp (spec 036 FR-13 –
// FR-16, D62). Internal.

#include "nnh/dialogue.hpp"

namespace nnh {

/// Reaches into Cinematic for its source files (friend of Cinematic).
struct CinematicAccess {
    static std::size_t node_offset();
    static void end_now(Cinematic& c); ///< the scene left: inactive, no bars, block lifted, CinematicEnded
    static void detach(Cinematic& c);  ///< unbinds (cinematic_scene.cpp)
};

} // namespace nnh
