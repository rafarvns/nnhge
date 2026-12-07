// A queue's voice (spec 036 FR-3, FR-6): a line's clip plays on the queue's SoundChannel (spec 035) when the line
// starts; ending the line stops it; pausing the queue pauses it. A clip's length comes from its sound slot (frames and
// rate), with or without audio output, so a voiced line lasts the same frames everywhere.

#include "audio/audio_internal.hpp"
#include "dialogue/queue_block.hpp"

namespace nnh::detail {

static_assert(static_cast<int>(AudioGroup::Dialogue) == 2, "DialogueDesc::voice_group's default names Dialogue");

int voice_clip_frames(const Sound* voice, std::uint32_t& frames, std::uint32_t& rate) {
    frames = rate = 0;
    if (voice == nullptr) return 0;
    const SoundSlot* slot = sound_get(SoundAccess::slot(*voice), SoundAccess::generation(*voice));
    if (slot == nullptr || slot->rate == 0) return 0;
    frames = slot->frames;
    rate = slot->rate;
    return clip_frames_60(frames, rate);
}

void voice_start(DialogueBlock& b, const Sound* voice) {
    if (voice == nullptr) return;
    b.voice.set_paused(b.paused);
    b.voice.play(*voice, {.volume = b.voice_volume});
}

void voice_stop(DialogueBlock& b) {
    if (b.voice.playing()) b.voice.stop();
}

void voice_pause(DialogueBlock& b, bool paused) { b.voice.set_paused(paused); }

} // namespace nnh::detail
