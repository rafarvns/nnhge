// AC-7 / FR-17 (spec 036): a program that uses only the dialogue queue. tests/dialogue.cmake builds it in Release and
// checks with the toolchain's nm that none of the text-drawing, subtitle or cinematic code came with it.

#include <nnh/app.hpp>
#include <nnh/dialogue.hpp>

int main() {
    if (!nnh::init({.title = "Dialogue queue only"})) return 1;
    auto made = nnh::DialogueQueue::create({.publish = true});
    if (!made) return 1;
    nnh::DialogueQueue radio = static_cast<nnh::DialogueQueue&&>(made.value());
    radio.say({.text = "Shield at forty percent.", .id = 1});
    radio.say({.text = "Hold your fire.", .id = 2});
    for (int f = 0; f < 600 && nnh::frame() && !radio.idle(); ++f) {
        radio.update();
        if (f == 30) radio.advance();
    }
    nnh::shutdown();
    return 0;
}
