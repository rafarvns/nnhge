// A queue's frame step and its lines' starts and ends (spec 036 FR-2, FR-3, FR-7, FR-8; plan "Timing and reveal"): a
// line started on frame f has elapsed 0 on f; update() adds one; the line ends in the update() where elapsed reaches its
// total; the breath counts down in the following updates and the next line starts in the update where it reaches 0
// (at once with no breath). Events are opt-in (DialogueDesc::publish).

#include "dialogue/queue_block.hpp"
#include "nnh/events.hpp"
#include "text/utf8.hpp"

namespace nnh::detail {
namespace {

const char* resolve(const DialogueBlock& b, DialogueText::Kind kind, std::uint32_t key, const char* given) {
    if (kind != DialogueText::Kind::Key) return given != nullptr ? given : "";
    const char* t = b.resolver ? b.resolver(key) : nullptr;
    return t != nullptr ? t : "";
}

/// Frees the first record and its copies (the oldest in the ring: text, then speaker).
void pop_first(DialogueBlock& b) {
    LineRecord& r = b.records[b.first];
    if (r.text_kind == DialogueText::Kind::Copy) b.ring.pop(r.text);
    if (r.speaker_kind == DialogueText::Kind::Copy) b.ring.pop(r.speaker);
    r = LineRecord{};
    b.first = (b.first + 1) % b.capacity;
    --b.count;
}

} // namespace

void queue_publish_idle(DialogueBlock& b) {
    if (b.publish) events::publish(DialogueIdle{b.tag});
}

void queue_start_next(DialogueBlock& b) {
    if (b.count == 0) return;
    const LineRecord& r = b.records[b.first];
    b.showing = true;
    b.started = true;
    b.elapsed = 0;
    b.breath_left = 0;
    b.text = resolve(b, r.text_kind, r.text_key, r.text);
    b.speaker = resolve(b, r.speaker_kind, r.speaker_key, r.speaker);
    b.length = count_reveal_chars(b.text);
    b.whole = r.show_whole;
    std::uint32_t frames = 0, rate = 0;
    voice_clip_frames(r.voice, frames, rate);
    b.total = line_frames(b.timing, FrameTime::from_ticks(r.duration), frames, rate, count_timed_chars(b.text));
    if (rate > 0) voice_start(b, r.voice);
    if (b.publish) events::publish(DialogueLineStarted{b.tag, r.id});
}

void queue_end_shown(DialogueBlock& b, LineEnd why) {
    if (!b.showing) return;
    const std::uint32_t id = b.records[b.first].id;
    voice_stop(b);
    b.showing = false;
    b.started = false;
    b.whole = false;
    b.text = b.speaker = "";
    pop_first(b);
    if (b.publish) events::publish(DialogueLineEnded{b.tag, id, why});
}

void queue_drop_waiting(DialogueBlock& b) {
    while (b.count > (b.showing ? 1 : 0)) {
        // the waiting lines are after the shown one: drop from the back, newest copies first
        const int last = (b.first + b.count - 1) % b.capacity;
        LineRecord& r = b.records[last];
        if (r.speaker_kind == DialogueText::Kind::Copy) b.ring.drop_newest(r.speaker);
        if (r.text_kind == DialogueText::Kind::Copy) b.ring.drop_newest(r.text);
        r = LineRecord{};
        --b.count;
    }
}

void queue_step(DialogueBlock& b) {
    if (b.paused) return;
    b.started = false;
    if (b.showing) {
        if (++b.elapsed < b.total) return;
        queue_end_shown(b, LineEnd::Finished);
        b.breath_left = b.breath;
        if (b.count == 0) {
            queue_publish_idle(b);
            return;
        }
    } else if (b.breath_left > 0) {
        --b.breath_left;
    }
    if (!b.showing && b.breath_left == 0 && b.count > 0) queue_start_next(b);
}

} // namespace nnh::detail
