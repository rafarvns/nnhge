// NNH_DEPRECATED declarations that nothing uses (spec 034 FR-11, AC-2): no warning at all, so this file
// compiles with -Werror (tests/version/check_deprecated.sh).
#include <nnh/version.hpp>

namespace game {

NNH_DEPRECATED("use new_function(); removed in 2.0") inline int old_function() {
    return 1;
}
inline int new_function() {
    return 2;
}
struct NNH_DEPRECATED("use NewType; removed in 2.0") OldType {
    int value = 2;
};
enum class Mode { Fast, Old NNH_DEPRECATED("use Mode::Fast; removed in 2.0") };
NNH_DEPRECATED("use new_variable; removed in 2.0") inline int old_variable = 3;

} // namespace game

int main() {
    return game::new_function() == 2 && game::Mode::Fast != game::Mode{1} ? 0 : 1;
}
