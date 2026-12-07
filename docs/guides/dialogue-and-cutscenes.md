# Dialogue and cutscenes

How to show timed lines of text with voices, draw them as subtitles and run a cutscene with the engine's parts (spec
036; API: [dialogue.md](../api/dialogue.md), experimental in 1.x). The demo is [`examples/dialogue`](../../examples/dialogue/main.cpp):
a radio conversation with a cut-in, a long line in a small box, and a cutscene with bars, advance and skip.

The engine times and reveals lines, plays their voices and blocks the controls during a cutscene. **What** is said
when, who moves in a cutscene and what a skip does stay your game's code: the patterns below show the usual ones.

## Radio chatter during play

One queue per kind of line (radio, tutorial hints), bound to the level's scene so it is updated before the scene and
emptied when the scene leaves:

```cpp
class Level : public nnh::Scene {
public:
    Level() : radio_(nnh::DialogueQueue::create({.publish = true, .tag = 1}).value()) { radio_.bind(*this); }
    void on_shield_low() { radio_.say({.text = "Shield at forty percent.", .speaker = "Control", .voice = &low_}); }
    void on_shield_critical() { radio_.cut({.text = "Shield critical!", .voice = &critical_}); } // now, not later
    void draw() override { nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 172, 304, 52}, radio_); }
private:
    nnh::DialogueQueue radio_;
    nnh::Sound low_, critical_;
};
```

A line lasts as long as its voice clip plus a short tail, or as long as its length suggests when it has no voice; the
defaults are the first game's ([dialogue.md](../api/dialogue.md#how-long-a-line-lasts)). To duck the music under
speech, add a rule once: `nnh::audio::duck_while(nnh::AudioGroup::Dialogue, nnh::AudioGroup::Music, {.level = 0.3f})`.

## A line said once, with a cooldown

"Low on fuel" should not repeat every frame the fuel is low. Keep the rule next to the event that triggers it:

```cpp
struct Bark {
    std::uint32_t id;
    int cooldown;          // frames before it may be said again
    int last = -100000;    // the frame it was last said
    bool once = false;     // only once per stage
    bool said = false;
};

bool try_say(nnh::DialogueQueue& q, Bark& b, const nnh::DialogueLine& line, int frame) {
    if ((b.once && b.said) || frame - b.last < b.cooldown) return false;
    if (!q.say(line)) return false; // a full queue: try again later
    b.last = frame;
    b.said = true;
    return true;
}
```

Use `waiting()` to drop low-priority barks when the radio is busy (`if (q.waiting() > 1) return;`), and `cut` for the
urgent ones.

## Hold to confirm

A cutscene's skip can need a hold (`CinematicOptions::skip_hold`, with `skip_progress()` for a ring on screen). For the
same pattern elsewhere — "hold A to sell" — input actions count the frames
([actions.md](../api/actions.md)):

```cpp
if (controls.held(Act::Confirm)) {
    const int held = controls.held_frames(Act::Confirm); // 1 on the press frame
    draw_ring(static_cast<float>(held) / 45.0f);
    if (held == 45) sell();                               // once, on the 45th frame
}
```

## Lines from data assets

A game with many lines can keep them in data files ([data.md](../api/data.md)) with a type of its own; the engine does
not define one (spec 036 Q8):

```cpp
struct Line {
    nnh::data::String<24> key;    // a localization key: DialogueText::name(key) with a resolver
    nnh::data::String<16> speaker;
    nnh::data::SoundRef voice;    // "voice/en/intro_1": the game picks the folder per language
    std::int32_t frames = 0;      // 0: timed from the voice or the text
};
NNH_DATA_TYPE(Line, "line", NNH_DATA_FIELD(key, .required = true), NNH_DATA_FIELD(speaker), NNH_DATA_FIELD(voice),
              NNH_DATA_FIELD(frames, .min = 0));
```

The voice per language is the game's choice too (spec 036 Q7): load `voice/<language>/<name>` with the language
`nnh::loc` uses, and give the queue the loaded `Sound`. A keyed text resolves when the line starts; after a language
switch, `refresh()` resolves the shown line again.

## A cutscene

```cpp
class Arrival : public nnh::Scene {
public:
    Arrival() : lines_(nnh::DialogueQueue::create().value()) {
        lines_.bind(*this);
        mode_.bind(*this);               // the scene's exit ends the mode at once
    }
    void on_enter() override {
        mode_.begin({.queue = &lines_}); // bars in; A advances the lines, START asks for a skip
        lines_.say({.text = "Tower, Kestrel. Beacon in sight.", .speaker = "Kestrel", .voice = &pilot_});
        lines_.say({.text = "Cleared to dock. Welcome home.", .speaker = "Tower", .voice = &tower_});
    }
    void update() override {
        if (mode_.skip_requested() && !skipping_) {   // see "Skipping" below
            skipping_ = true;
            nnh::transition::cover({.on_covered = [this] { finish(); }});
        }
        if (!skipping_ && mode_.active() && lines_.idle()) finish();
    }
    void draw() override {
        draw_ships();
        mode_.draw();                                 // layer 13: under a UI (14) and a transition (15)
        nnh::dialogue::draw_subtitle(nnh::Screen::Bottom, {8, 172, 304, 52}, lines_);
    }
private:
    void finish() { lines_.clear(); mode_.end(); dock_the_ship(); }
    nnh::DialogueQueue lines_;
    nnh::Cinematic mode_;
    nnh::Sound pilot_, tower_;
    bool skipping_ = false;
};
```

While the mode is active the game's input reads idle; the mode reads its own buttons below the block. A pause menu
opened during a cutscene would read blocked input too: end the mode first, or treat the skip request as the menu
button.

### Skipping

A skip is only a request (spec 036 Q9): the mode never changes game state. The usual skip is a fade
([transition.md](../api/transition.md)): `transition::cover` covers the screens, `on_covered` puts the world where the
cutscene would have left it (lines cleared, the mode ended, the ship docked), and the reveal shows the result. Call
`clear_skip()` if the skip can be refused.

## Drawing lines your own way

`draw_subtitle` is one way to look. For another, use the queue's counts with the text calls it is built from
([text.md](../api/text.md#drawing-part-of-a-text)):

```cpp
nnh::TextOptions o{.wrap_width = 200};
o.max_chars = queue.visible_chars();       // what has come in; no word moves while it does
nnh::gfx::draw_text(nnh::Screen::Top, {100, 80}, queue.text(), o);
```

A UI label can show the line too: `ui.set_reveal_chars(label, queue.visible_chars())` every frame
([ui.md](../api/ui.md#typewriter-text)).

## Testing

Log a line on `DialogueLineStarted`/`DialogueLineEnded` and let a script `expect` it
([testing on the console](testing-on-the-console.md)). Lines are timed in whole frames from the clips' sample counts,
so the same script passes in the simulator and on the console, with or without sound. Expect one line per frame: a
line's end and the next line's start (with no breath) are logged on the same frame.
