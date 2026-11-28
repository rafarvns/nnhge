// The deprecated-keyword probe's game (tests/version/deprecated_keyword/project): a game that only starts and
// stops.
#include <nnh/app.hpp>

int main() {
    if (!nnh::init({.title = NNH_GAME_TITLE})) return 1;
    nnh::shutdown();
    return 0;
}
