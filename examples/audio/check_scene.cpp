#include "check_scene.hpp"

#include <cstdio>
#include <nnh/checksum.hpp>
#include <nnh/gfx.hpp>

namespace {

using nnh::AudioGroup;
using nnh::Duck;
namespace audio = nnh::audio;

constexpr int kFrames = 240;

/// The requests of frame `f` (the step of the next nnh::frame() sees them).
void requests(int f) {
    switch (f) {
    case 0:
        audio::duck(AudioGroup::Interface, Duck{.level = 0.25f, .attack = 0.2f, .hold = 0.3f, .release = 0.4f});
        audio::duck(AudioGroup::Dialogue, Duck{.level = 0.6f, .attack = 0.05f, .hold = 0.0f, .release = 1.0f});
        break;
    case 6: audio::release_duck(AudioGroup::Interface); break; // during the attack: it goes on through the hold
    case 20: audio::release_duck(AudioGroup::Dialogue); break;
    case 50: audio::duck(AudioGroup::Dialogue, Duck{.level = 0.1f, .attack = 0.33f}); break; // mid-release: no jump
    case 70: audio::duck(AudioGroup::Interface, Duck{.level = 1.7f, .attack = 0.1f}); break; // clamped to 1
    case 90: audio::release_duck(AudioGroup::Dialogue); break;
    case 120: audio::duck(AudioGroup::Interface, Duck{.level = 0.05f, .attack = 0.0083f, .hold = 0.0084f, .release = 0.75f});
        break;
    case 121: audio::release_duck(AudioGroup::Interface); break;
    case 160: audio::duck(AudioGroup::Dialogue, Duck{.level = 0.45f, .attack = 0.5f, .hold = 0.2f, .release = 0.3f}); break;
    case 175: audio::release_duck(AudioGroup::Dialogue); break; // everything idle again by frame 240
    default: break;
    }
}

} // namespace

void CheckScene::on_enter() {
    frame_ = 0;
    sum_ = nnh::Checksum{};
    done_ = false;
    requests(0);
    NNH_LOG_INFO(demo, "audio: self-check started");
}

void CheckScene::update() {
    if (done_) return nnh::scenes::pop();
    sum_.add(audio::duck_level(AudioGroup::Interface)).add(audio::duck_level(AudioGroup::Dialogue));
    if (++frame_ < kFrames) return requests(frame_);
    done_ = true;
    const bool idle = audio::duck_level(AudioGroup::Interface) == 1.0f && audio::duck_level(AudioGroup::Dialogue) == 1.0f;
    const auto sum = static_cast<unsigned>(sum_.value());
    if (sum == kAudioSelfCheck && idle) {
        NNH_LOG_INFO(demo, "audio: PASS %08X", sum);
    } else {
        NNH_LOG_ERROR(demo, "audio: FAIL %08X (expected %08X%s)", sum, static_cast<unsigned>(kAudioSelfCheck),
                      idle ? "" : ", ducks not back to 1");
    }
}

void CheckScene::draw() {
    char line[64];
    std::snprintf(line, sizeof line, "self-check: frame %d/%d  %08X", frame_, kFrames, static_cast<unsigned>(sum_.value()));
    nnh::gfx::draw_text(nnh::Screen::Bottom, {12, 220}, line, {.layer = 9});
}
