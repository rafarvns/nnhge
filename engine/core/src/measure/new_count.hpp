#pragma once
// The operator new count (spec 038 FR-12, D71): note_new() increments it (the opt-in count_new_hook.cpp, a game's own
// operator new, the test framework's counter); each present point snapshots the frame's calls.

namespace nnh::detail {

/// A present point: the calls since the previous one become "the last frame".
void new_count_frame();

/// The COUNT_NEW library is linked: counting_new() is true even before the first new.
void new_count_enable();

} // namespace nnh::detail
