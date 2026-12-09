#include "check_scene.hpp"

#include <nnh/gfx.hpp>

namespace {

constexpr int kFrames = 600;

const char* keyed(std::uint32_t key) {
    if (key == nnh::detail::fnv1a32("check.keyed")) return "A keyed line, resolved when it starts.";
    return key == 77 ? "Navigator" : nullptr;
}

nnh::DialogueQueue make_queue(const nnh::DialogueDesc& d) {
    auto q = nnh::DialogueQueue::create(d);
    if (!q) NNH_LOG_ERROR(demo, "dialogue: %s", q.error().message);
    return q ? static_cast<nnh::DialogueQueue&&>(q.value()) : nnh::DialogueQueue{};
}

void fold(nnh::Checksum& s, const nnh::DialogueQueue& q) {
    s.add(q.id()).add(q.elapsed()).add(q.total()).add(q.visible_chars()).add(q.text_chars()).add(q.waiting());
    s.add(static_cast<int>(q.showing()) | static_cast<int>(q.just_started()) << 1 | static_cast<int>(q.idle()) << 2);
}

} // namespace

CheckScene::CheckScene(Demo& demo, bool alone)
    : demo_(demo), alone_(alone), a_(make_queue({.publish = true, .tag = 11, .resolver = &keyed})),
      b_(make_queue({.text_bytes = 256, .pace = nnh::RevealPace::Fixed, .chars_per_frame = 0.5f, .publish = true,
                     .tag = 12})) {
    a_.bind(*this);
    b_.bind(*this);
    mode_.bind(*this);
}

void CheckScene::on_enter() {
    frame_ = 0;
    sum_ = nnh::Checksum{};
    done_ = false;
    started_ = nnh::events::subscribe<nnh::DialogueLineStarted>(
        [this](const nnh::DialogueLineStarted& e) { sum_.add(frame_).add(1u).add(e.tag).add(e.id); });
    ended_ = nnh::events::subscribe<nnh::DialogueLineEnded>([this](const nnh::DialogueLineEnded& e) {
        sum_.add(frame_).add(2u).add(e.tag).add(e.id).add(static_cast<int>(e.reason));
    });
    idle_ = nnh::events::subscribe<nnh::DialogueIdle>([this](const nnh::DialogueIdle& e) { sum_.add(frame_).add(3u).add(e.tag); });
    mode_started_ = nnh::events::subscribe<nnh::CinematicStarted>(
        [this](const nnh::CinematicStarted& e) { sum_.add(frame_).add(4u).add(e.tag); });
    mode_ended_ = nnh::events::subscribe<nnh::CinematicEnded>(
        [this](const nnh::CinematicEnded& e) { sum_.add(frame_).add(5u).add(e.tag); });
    NNH_LOG_INFO(demo, "dialogue: self-check started");
    script(0);
}

void CheckScene::script(int f) {
    const nnh::Sound* c = demo_.clips;
    switch (f) {
    case 0:
        a_.say({.text = "Control, this is Kestrel.", .speaker = "Kestrel", .voice = &c[kRadio1], .id = 1});
        a_.say({.text = "Two contacts, bearing two seven zero.", .id = 2});
        a_.say({.text = nnh::DialogueText::name("check.keyed"), .speaker = nnh::DialogueText::key(77), .id = 3});
        b_.say({.text = "A slow line at half a character per frame, shown whole by an advance.", .id = 101});
        break;
    case 20: mode_.begin({.frames_in = 15, .frames_out = 10, .ease = nnh::Ease::CubicInOut, .tag = 21}); break;
    case 50:
    case 60: a_.advance(); break; // whole, then ended
    case 100: b_.advance(); break;
    case 150: a_.cut({.text = "Contact! Break left!", .voice = &c[kUrgent], .id = 9}); break;
    case 200: a_.say({.text = nnh::DialogueText::borrow("Breaking left."), .speaker = "Kestrel", .voice = &c[kRadio2], .id = 4}); break;
    case 230: b_.say({.text = "Second slow line.", .speaker = "Tower", .id = 102}); break;
    case 260: a_.set_paused(true); break;
    case 300:
        a_.set_paused(false);
        mode_.end();
        break;
    case 400: a_.clear(); break;
    case 410: a_.say({.text = "Exactly forty-five frames.", .duration = nnh::Frames{45}, .id = 5}); break;
    case 420: b_.cut({.text = "Cut in, then cleared.", .voice = &c[kTower], .id = 103}); break;
    case 480: b_.clear(); break;
    default: break;
    }
}

void CheckScene::update() {
    if (done_) {
        if (alone_) nnh::scenes::pop(); // the last scene: nnh::run() ends
        else nnh::scenes::replace(*demo_.radio);
        return;
    }
    fold(sum_, a_);
    fold(sum_, b_);
    sum_.add(mode_.progress()).add(static_cast<int>(mode_.active()));
    if (++frame_ < kFrames) return script(frame_);
    done_ = true;
    const auto sum = static_cast<unsigned>(sum_.value());
    if (sum == kDialogueSelfCheck && a_.idle() && b_.idle()) {
        NNH_LOG_INFO(demo, "dialogue: PASS %08X", sum);
    } else {
        NNH_LOG_ERROR(demo, "dialogue: FAIL %08X (expected %08X%s)", sum, static_cast<unsigned>(kDialogueSelfCheck),
                      a_.idle() && b_.idle() ? "" : ", queues not idle");
    }
}

void CheckScene::draw() {
    mode_.draw();
    nnh::gfx::draw_text(nnh::Screen::Bottom, {8, 8}, "Self-check...", {.color = nnh::colors::gray});
    nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 120, 304, 52}, a_);
    nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 60, 304, 52}, b_);
}
