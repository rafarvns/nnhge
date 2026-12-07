#pragma once
// A dialogue queue's block (spec 036 D62; plan "Data and memory"): a header (settings in frames and ticks, the shown
// line's state and resolved texts, the voice channel, the scene attachment), the line records (a circular FIFO whose
// first record is the shown line while one shows) and the text ring's bytes. One allocation (tag `dialogue`). Internal.

#include <cstdint>

#include "dialogue/line_timing.hpp"
#include "dialogue/text_ring.hpp"
#include "nnh/audio.hpp"
#include "nnh/dialogue.hpp"
#include "nnh/log.hpp"
#include "scene/scene_attachments.hpp"

NNH_LOG_CHANNEL_EXTERN(dialogue);

namespace nnh::detail {

/// One line waiting or shown: its text and speaker as given (copies already in the ring).
struct LineRecord {
    const char* text = nullptr;    ///< Copy (in the ring) or Borrow
    const char* speaker = nullptr; ///< the same
    const Sound* voice = nullptr;
    std::uint32_t text_key = 0;
    std::uint32_t speaker_key = 0;
    std::uint32_t id = 0;
    std::int32_t duration = 0;     ///< ticks (0: from the voice or the text)
    DialogueText::Kind text_kind = DialogueText::Kind::None;
    DialogueText::Kind speaker_kind = DialogueText::Kind::None;
    bool show_whole = false;
};

struct DialogueBlock {
    // settings
    LineTiming timing{};
    int breath = 0;           ///< frames
    int lead = 0;             ///< frames (BeforeEnd)
    std::uint32_t rate = 0;   ///< 16.16 characters per frame (Fixed)
    RevealPace pace = RevealPace::BeforeEnd;
    bool advance_ends_line = false;
    bool publish = false;
    std::uint32_t tag = 0;
    float voice_volume = 1.0f;
    DialogueResolver resolver{};
    // the records: [first, first + count) in a circle of `capacity`; while `showing`, records[first] is the shown line
    LineRecord* records = nullptr;
    int capacity = 0;
    int first = 0;
    int count = 0;
    TextRing ring{};
    // the shown line
    bool showing = false;
    bool whole = false;        ///< shown whole (show_whole, or a first advance)
    bool started = false;      ///< just_started()
    bool paused = false;
    int elapsed = 0;
    int total = 0;
    int breath_left = 0;
    int length = 0;            ///< its characters (the reveal unit)
    const char* text = "";     ///< resolved
    const char* speaker = "";
    SoundChannel voice{};
    // D30
    Scene* scene = nullptr;
    SceneAttachment attachment{};
};

void dialogue_misuse(const char* what);

/// The shown line's record (call only while showing).
inline LineRecord& shown_record(DialogueBlock& b) { return b.records[b.first]; }

/// Starts the first waiting line now: resolves its texts, times it, plays its voice, publishes. (queue_update.cpp)
void queue_start_next(DialogueBlock& b);
/// Ends the shown line for `why`: stops its voice, frees its record and copies, publishes. (queue_update.cpp)
void queue_end_shown(DialogueBlock& b, LineEnd why);
/// Drops every waiting line (no events). (queue_update.cpp)
void queue_drop_waiting(DialogueBlock& b);
/// One frame (queue_update.cpp).
void queue_step(DialogueBlock& b);
/// Publishes DialogueIdle when `publish` is set (queue_update.cpp).
void queue_publish_idle(DialogueBlock& b);

/// The voice (queue_voice.cpp): a clip's 60 Hz frames (0: none or not loaded), play at a line's start, stop.
int voice_clip_frames(const Sound* voice, std::uint32_t& frames, std::uint32_t& rate);
void voice_start(DialogueBlock& b, const Sound* voice);
void voice_stop(DialogueBlock& b);
void voice_pause(DialogueBlock& b, bool paused);

/// D30 (queue_scene.cpp).
void queue_unbind(DialogueBlock& b);

} // namespace nnh::detail
