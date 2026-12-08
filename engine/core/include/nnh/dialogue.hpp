#pragma once
/// @file nnh/dialogue.hpp
/// Experimental in 1.x (docs/api/stability.md): names and behaviour may change in a minor release.
/// Dialogue lines and cutscene presentation (spec 036, decision D62): a queue of timed lines that
/// reveal letter by letter and play their voice, a cinematic mode (letterbox bars, the game's controls blocked, advance
/// and skip), and a ready subtitle that draws a queue's line as pages. Each part works alone: a game that only queues
/// lines links no drawing or cinematic code. See docs/api/dialogue.md and docs/guides/dialogue-and-cutscenes.md.
/// @code
/// nnh::DialogueQueue radio = nnh::DialogueQueue::create({.publish = true}).value();
/// radio.bind(*this);                                   // updated before the scene, cleared after its on_exit()
/// radio.say({.text = "Shield at forty percent.", .voice = &line1, .id = 1});
/// radio.cut({.text = "Shield critical!", .id = 2});    // ends line 1 now, drops what waits, shows this one
/// nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 180, 304, 52}, radio);
/// @endcode

#include <cstdint>

#include "nnh/detail/name_hash.hpp"
#include "nnh/detail/small_function.hpp"
#include "nnh/ease.hpp"
#include "nnh/gfx.hpp"
#include "nnh/input.hpp"
#include "nnh/result.hpp"
#include "nnh/time.hpp"

namespace nnh {

class Scene;
class Sound;
enum class AudioGroup : std::uint8_t; // <nnh/audio.hpp>

namespace detail {
struct DialogueBlock;
}

/// A line's text or speaker: a copy into the queue's text bytes (a string converts to one), a pointer the game keeps
/// alive until the line ends, or a key the queue's resolver turns into text when the line starts (and on refresh()).
class DialogueText {
public:
    enum class Kind : std::uint8_t { None, Copy, Borrow, Key };
    constexpr DialogueText() = default;
    // NOLINTNEXTLINE(google-explicit-constructor): implicit on purpose, `.text = "Hello"` copies.
    constexpr DialogueText(const char* utf8) : kind_(utf8 != nullptr ? Kind::Copy : Kind::None), text_(utf8) {}
    static constexpr DialogueText copy(const char* utf8) { return DialogueText(utf8); }
    static constexpr DialogueText borrow(const char* utf8) {
        DialogueText t(utf8);
        if (utf8 != nullptr) t.kind_ = Kind::Borrow;
        return t;
    }
    static constexpr DialogueText key(std::uint32_t key) {
        DialogueText t;
        t.kind_ = Kind::Key;
        t.key_ = key;
        return t;
    }
    /// A key named by a string: FNV-1a 32 of the name (as localization keys and data paths).
    static constexpr DialogueText name(const char* name) { return key(detail::fnv1a32(name)); }

    constexpr Kind kind() const { return kind_; }
    constexpr const char* text() const { return text_; }     ///< Copy, Borrow
    constexpr std::uint32_t key_value() const { return key_; } ///< Key

private:
    Kind kind_ = Kind::None;
    const char* text_ = nullptr;
    std::uint32_t key_ = 0;
};

/// Turns a keyed text into UTF-8 when a line starts; null or no resolver: "". The text must stay valid until the line
/// ends (or the next refresh()). Captures: 16 bytes, trivially copyable (a pointer, `this`).
using DialogueResolver = detail::SmallFunction<const char*(std::uint32_t key)>;

/// One line (FR-1). Only `text` is needed.
struct DialogueLine {
    DialogueText text;
    DialogueText speaker{};
    const Sound* voice = nullptr; ///< borrowed: keep it loaded while the line waits or shows
    FrameTime duration{};         ///< > 0: exactly this long (wins over the voice and the text)
    std::uint32_t id = 0;         ///< the game's; carried by the queries and the events
    bool show_whole = false;      ///< the whole text from the first frame
};

/// How a line's characters come in (FR-4).
enum class RevealPace : std::uint8_t {
    BeforeEnd, ///< a constant pace that shows the whole text `reveal_lead` before the line ends
    Fixed,     ///< `chars_per_frame`
};

/// A queue's settings (FR-3 – FR-8). The timing defaults are the first game's (spec 036 Q2): base 72 frames, 3.3 per
/// character, at least 150 from a text, a voice's tail 18, a breath of 24 between lines, the text whole 42 frames before
/// a line ends.
struct DialogueDesc {
    int capacity = 16;              ///< lines: the one shown and those waiting (1..1024)
    int text_bytes = 512;           ///< for copied texts and speakers, NULs included (0..65536)
    FrameTime base = Duration::from_ms(1200);       ///< a text's time: base + per_char × characters (no spaces)
    FrameTime per_char = Duration::from_ms(55);
    FrameTime min_text = Duration::from_ms(2500);   ///< the least a time from the text gives
    FrameTime tail = Duration::from_ms(300);        ///< after a voice clip
    FrameTime breath = Duration::from_ms(400);      ///< between two lines
    RevealPace pace = RevealPace::BeforeEnd;
    FrameTime reveal_lead = Duration::from_ms(700); ///< BeforeEnd: whole this long before the line ends
    float chars_per_frame = 1.0f;                   ///< Fixed (kept exactly in 16.16, as the UI's reveal)
    bool advance_ends_line = false;                 ///< one-step advance (Q3); default: show whole, then end
    AudioGroup voice_group = static_cast<AudioGroup>(2); ///< AudioGroup::Dialogue
    float voice_volume = 1.0f;
    std::uint8_t voice_priority = 192;
    bool publish = false;           ///< publish DialogueLineStarted / DialogueLineEnded / DialogueIdle
    std::uint32_t tag = 0;          ///< carried by every event: tells two queues apart
    DialogueResolver resolver{};    ///< for keyed texts and speakers
};

/// Why a line ended.
enum class LineEnd : std::uint8_t { Finished, Advanced, Cut, Cleared };

/// Published (with DialogueDesc::publish) when a line starts, ends, and when the queue becomes idle; delivered in the
/// next nnh::frame(). Queries change at once.
struct DialogueLineStarted {
    std::uint32_t tag;
    std::uint32_t id;
};
struct DialogueLineEnded {
    std::uint32_t tag;
    std::uint32_t id;
    LineEnd reason;
};
struct DialogueIdle {
    std::uint32_t tag;
};

/// A queue of lines (FR-1 – FR-8): one block of memory (tag `dialogue`) made by create(), nothing allocated after.
/// Lines are timed in whole 60 Hz frames on the frame clock: the same frames on every system, with or without audio
/// output. Move-only; destroying it stops its voice and unbinds it.
class DialogueQueue {
public:
    /// Errors: InvalidArgument (a setting out of range), OutOfMemory.
    static Result<DialogueQueue> create(const DialogueDesc& desc = {});

    DialogueQueue() = default;
    ~DialogueQueue();
    DialogueQueue(DialogueQueue&& other) noexcept;
    DialogueQueue& operator=(DialogueQueue&& other) noexcept;
    DialogueQueue(const DialogueQueue&) = delete;
    DialogueQueue& operator=(const DialogueQueue&) = delete;

    /// Adds a line after the waiting ones; on an idle queue (no breath left) it starts at once. False: the queue is
    /// full or its copy doesn't fit (nothing changes; it never overwrites).
    bool say(const DialogueLine& line);
    /// Ends the shown line (LineEnd::Cut), drops the waiting ones and shows `line` at once (no breath).
    void cut(const DialogueLine& line);
    /// The player's skip (FR-5): a line still coming in shows whole; a whole line ends (LineEnd::Advanced), the breath
    /// before the next. With `advance_ends_line`, it ends at once.
    void advance();
    /// Ends the shown line (LineEnd::Cleared) and drops the waiting ones: idle at once.
    void clear();
    /// One 60 Hz frame: the shown line's time, its end, the breath, the next line. Call it once per frame before saying
    /// lines, or bind() the queue to a scene.
    void update();
    /// D30: updated right before the scene's update(), cleared silently after its on_exit(). One scene at a time.
    void bind(Scene& scene);
    void unbind();
    /// Freezes the queue's time, its reveal and its voice (the game's pause menu).
    void set_paused(bool paused);
    bool paused() const;
    /// Resolves the shown line's keyed text and speaker again (after a language switch); its time is kept.
    void refresh();

    bool valid() const { return block_ != nullptr; }
    bool idle() const;          ///< nothing shown, nothing waiting
    bool showing() const;       ///< a line is shown
    bool just_started() const;  ///< the shown line started since the last update()
    std::uint32_t id() const;   ///< the shown line's id (0: none)
    const char* text() const;   ///< the shown line's text ("" when none)
    const char* speaker() const;///< its speaker ("" when none)
    int waiting() const;        ///< lines waiting after the shown one
    int elapsed() const;        ///< frames the shown line has been shown
    int total() const;          ///< frames it lasts
    int visible_chars() const;  ///< characters to show (TextOptions::max_chars' unit)
    int text_chars() const;     ///< the text's characters in that unit
    bool fully_visible() const;

private:
    detail::DialogueBlock* block_ = nullptr;
};

/// The cinematic mode's options (FR-13 – FR-16).
struct CinematicOptions {
    int bar_height = 24;            ///< pixels at the top and bottom edges of the top screen
    Color color = colors::black;
    int frames_in = 20;             ///< frames the bars take to come in (0: at once)
    int frames_out = 20;
    Easing ease = Ease::QuadOut;
    bool bottom = false;            ///< also cover the bottom screen's edges
    int layer = 13;                 ///< under a UI (14) and a transition (15); drawn with ignore_camera
    std::uint32_t advance = static_cast<std::uint32_t>(Button::A);  ///< button mask; 0: none
    std::uint32_t skip = static_cast<std::uint32_t>(Button::Start); ///< button mask; 0: none
    int skip_hold = 0;              ///< frames the skip must be held (0: a press)
    DialogueQueue* queue = nullptr; ///< the advance control calls its advance()
    std::uint32_t tag = 0;          ///< carried by its events
};

struct CinematicStarted {
    std::uint32_t tag;
};
struct CinematicEnded {
    std::uint32_t tag;
};
struct CinematicSkipRequested {
    std::uint32_t tag;
};

/// The cinematic mode: a value the game owns. While active, the game's input reads idle (a blocker of its own; held
/// controls wait for their release when it ends), the mode reads its advance and skip buttons below the block (not
/// while the debug overlay's live panel has the controls), and draw() shows the bars. Not movable; destroying it ends it
/// (block lifted, no event).
class Cinematic {
public:
    Cinematic() = default;
    ~Cinematic();
    Cinematic(const Cinematic&) = delete;
    Cinematic& operator=(const Cinematic&) = delete;

    /// Bars in, the game's input blocked, CinematicStarted. Again while active: the options change, nothing else.
    void begin(const CinematicOptions& options = {});
    /// Bars out over frames_out (the block lifts now), CinematicEnded. Inactive: nothing.
    void end();
    /// One frame: the bars, the advance and skip controls. Or bind() it to a scene.
    void update();
    /// D30: updated right before the scene's update(); the scene's exit ends the mode at once (no bars left, the block
    /// lifted, CinematicEnded published).
    void bind(Scene& scene);
    void unbind();
    /// The bars on the top screen (and the bottom one with `bottom`), through gfx::fill_rect. Nothing when gone.
    void draw() const;

    bool active() const { return active_; }           ///< between begin() and end()
    float progress() const;                           ///< the bars, 0..1 (eased)
    bool skip_requested() const { return skip_requested_; }
    float skip_progress() const;                      ///< 0..1 while the skip is held (skip_hold > 0)
    void clear_skip() { skip_requested_ = false; }

private:
    friend struct CinematicAccess;
    CinematicOptions options_{};
    int frame_ = 0;                 ///< bar frames: 0..frames_in going in, frames_out..0 going out
    int skip_held_ = 0;
    std::uint8_t phase_ = 0;        ///< 0 gone, 1 in, 2 out
    bool active_ = false;
    bool skip_requested_ = false;
    bool skip_armed_ = false;       ///< the skip was up since begin() (a held START doesn't skip at once)
    bool advance_armed_ = false;
    Scene* scene_ = nullptr;
    alignas(void*) unsigned char node_[3 * sizeof(void*)] = {}; ///< the scene attachment (cinematic_scene.cpp)
};

namespace cinematic {

/// The bars' rectangles on a screen.
struct Bars {
    Rect top;
    Rect bottom;
};
/// Pure (FR-13): the bars of `screen` at `progress` (0..1, eased already) for `height` pixels, whole-pixel edges.
Bars bar_rects(Screen screen, float progress, int height);

} // namespace cinematic

/// The ready subtitle's look (FR-12).
struct SubtitleStyle {
    TextOptions text{};             ///< the line's text (wrap_width 0: the box's width); layer and camera too
    Color speaker_color = colors::yellow;
    bool show_speaker = true;       ///< the speaker on the box's first line
    bool more_mark = true;          ///< a mark at the bottom right when the page is whole and more pages follow
    Color more_color = colors::white;
};

namespace dialogue {

/// FR-12: a queue's shown line as pages in `box`: the speaker on top, the page (the lines that fit) holding the last
/// visible character, a "more" mark when that page shows whole and more follow. A line of at most 32 wrapped lines (more
/// asserts; Release draws the first 32). Public gfx calls only; no allocation.
void draw_subtitle(Screen screen, Rect box, const DialogueQueue& queue, const SubtitleStyle& style = {});

} // namespace dialogue
} // namespace nnh
