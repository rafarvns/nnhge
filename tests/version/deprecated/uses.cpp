// NNH_DEPRECATED on each kind of declaration, each used once (spec 034 FR-11, AC-2): with
// -Werror=deprecated-declarations this file must fail, and the output must hold every message
// (tests/version/check_deprecated.sh).
#include <nnh/version.hpp>

namespace game {

NNH_DEPRECATED("use new_function(); removed in 2.0 [function]") inline int old_function() {
    return 1;
}
struct NNH_DEPRECATED("use NewType; removed in 2.0 [type]") OldType {
    int value = 2;
};
enum class Mode { Fast, Old NNH_DEPRECATED("use Mode::Fast; removed in 2.0 [enumerator]") };
NNH_DEPRECATED("use new_variable; removed in 2.0 [variable]") inline int old_variable = 3;

} // namespace game

int main() {
    const game::OldType t;
    const game::Mode m = game::Mode::Old;
    return game::old_function() + t.value + game::old_variable + (m == game::Mode::Fast ? 1 : 0);
}
