// Dialogue queues (spec 036 FR-1 – FR-5, FR-7, FR-8): create (one block), moves, say/cut/advance/clear, pause, refresh
// and the queries. The frame step and the events are in queue_update.cpp, the voice in queue_voice.cpp.

#include <new>

#include "dialogue/queue_block.hpp"
#include "nnh/assert.hpp"
#include "nnh/memory.hpp"
#include "text/utf8.hpp"

NNH_MEM_TAG(dialogue);
NNH_LOG_CHANNEL(dialogue);

namespace nnh {
namespace detail {

void dialogue_misuse(const char* what) {
    NNH_LOG_ERROR(dialogue, "%s", what);
    NNH_ASSERT(false, "%s", what);
}

namespace {

constexpr int kMaxCapacity = 1024;
constexpr int kMaxTextBytes = 65536;

std::size_t align8(std::size_t n) { return (n + 7u) & ~std::size_t{7}; }

/// Copies a Copy text into the ring; other kinds pass through. False when it doesn't fit.
bool keep_text(DialogueBlock& b, const DialogueText& t, const char*& out, std::uint32_t& key) {
    out = nullptr;
    key = t.key_value();
    if (t.kind() == DialogueText::Kind::Copy) {
        out = b.ring.push(t.text());
        return out != nullptr;
    }
    if (t.kind() == DialogueText::Kind::Borrow) out = t.text();
    return true;
}

Error check_desc(const DialogueDesc& d) {
    if (d.capacity < 1 || d.capacity > kMaxCapacity) {
        return Error::make(ErrorCode::InvalidArgument, "dialogue capacity %d: must be 1..%d", d.capacity, kMaxCapacity);
    }
    if (d.text_bytes < 0 || d.text_bytes > kMaxTextBytes) {
        return Error::make(ErrorCode::InvalidArgument, "dialogue text_bytes %d: must be 0..%d", d.text_bytes, kMaxTextBytes);
    }
    const FrameTime times[] = {d.base, d.per_char, d.min_text, d.tail, d.breath, d.reveal_lead};
    for (const FrameTime& t : times) {
        if (!t.valid()) return Error::make(ErrorCode::InvalidArgument, "dialogue: a time outside 0..1 hour");
    }
    std::uint32_t rate = 0;
    if (d.pace == RevealPace::Fixed && !line_reveal_rate(d.chars_per_frame, rate)) {
        return Error::make(ErrorCode::InvalidArgument, "dialogue chars_per_frame: must be > 0 and finite");
    }
    if (!(d.voice_volume >= 0.0f && d.voice_volume <= 1.0f)) {
        return Error::make(ErrorCode::InvalidArgument, "dialogue voice_volume: must be 0..1");
    }
    return Error{ErrorCode::None, {}};
}

} // namespace
} // namespace detail

Result<DialogueQueue> DialogueQueue::create(const DialogueDesc& desc) {
    const Error e = detail::check_desc(desc);
    if (e.code != ErrorCode::None) return e;
    const std::size_t header = detail::align8(sizeof(detail::DialogueBlock));
    const std::size_t records = detail::align8(sizeof(detail::LineRecord) * static_cast<std::size_t>(desc.capacity));
    const std::size_t bytes = header + records + static_cast<std::size_t>(desc.text_bytes);
    MemTag& tag = NNH_MEM_TAG_REF(dialogue);
    // aligned as the block asks: its resolver's storage is aligned as std::max_align_t (16 on i386 and x86-64)
    constexpr std::size_t align = alignof(detail::DialogueBlock) > 8 ? alignof(detail::DialogueBlock) : 8;
    auto* raw = static_cast<unsigned char*>(mem::alloc(MemRegion::Heap, tag, bytes, align));
    if (raw == nullptr) return Error::make(ErrorCode::OutOfMemory, "dialogue: no memory for a queue (%zu bytes)", bytes);
    auto* b = ::new (raw) detail::DialogueBlock{};
    b->records = reinterpret_cast<detail::LineRecord*>(raw + header);
    for (int i = 0; i < desc.capacity; ++i) ::new (&b->records[i]) detail::LineRecord{};
    b->capacity = desc.capacity;
    b->ring = detail::TextRing(reinterpret_cast<char*>(raw + header + records), desc.text_bytes);
    b->timing = {desc.base.ticks, desc.per_char.ticks, desc.min_text.ticks, desc.tail.ticks};
    b->breath = detail::whole_frames(desc.breath.ticks);
    b->lead = detail::whole_frames(desc.reveal_lead.ticks);
    b->pace = desc.pace;
    if (desc.pace == RevealPace::Fixed) detail::line_reveal_rate(desc.chars_per_frame, b->rate);
    b->advance_ends_line = desc.advance_ends_line;
    b->publish = desc.publish;
    b->tag = desc.tag;
    b->voice_volume = desc.voice_volume;
    b->resolver = desc.resolver;
    b->voice = SoundChannel({.group = desc.voice_group, .priority = desc.voice_priority});
    DialogueQueue q;
    q.block_ = b;
    return q;
}

DialogueQueue::~DialogueQueue() {
    if (block_ == nullptr) return;
    detail::queue_unbind(*block_);
    detail::voice_stop(*block_);
    block_->~DialogueBlock();
    mem::free(block_);
    block_ = nullptr;
}

DialogueQueue::DialogueQueue(DialogueQueue&& other) noexcept : block_(other.block_) { other.block_ = nullptr; }

DialogueQueue& DialogueQueue::operator=(DialogueQueue&& other) noexcept {
    if (this != &other) {
        this->~DialogueQueue();
        block_ = other.block_;
        other.block_ = nullptr;
    }
    return *this;
}

bool DialogueQueue::say(const DialogueLine& line) {
    if (block_ == nullptr) {
        detail::dialogue_misuse("DialogueQueue::say on an empty queue");
        return false;
    }
    detail::DialogueBlock& b = *block_;
    if (b.count >= b.capacity) return false;
    detail::LineRecord r;
    const int copies = b.ring.count();
    if (!detail::keep_text(b, line.text, r.text, r.text_key) ||
        !detail::keep_text(b, line.speaker, r.speaker, r.speaker_key)) {
        if (b.ring.count() > copies) b.ring.drop_newest(r.text); // the text fitted, the speaker didn't
        return false;
    }
    r.voice = line.voice;
    r.id = line.id;
    r.duration = line.duration.valid() ? line.duration.ticks : 0;
    r.text_kind = line.text.kind();
    r.speaker_kind = line.speaker.kind();
    r.show_whole = line.show_whole;
    b.records[(b.first + b.count) % b.capacity] = r;
    ++b.count;
    if (!b.showing && b.breath_left == 0 && b.count == 1) detail::queue_start_next(b);
    return true;
}

void DialogueQueue::cut(const DialogueLine& line) {
    if (block_ == nullptr) {
        detail::dialogue_misuse("DialogueQueue::cut on an empty queue");
        return;
    }
    detail::DialogueBlock& b = *block_;
    if (b.showing) detail::queue_end_shown(b, LineEnd::Cut);
    detail::queue_drop_waiting(b);
    b.breath_left = 0;
    if (!say(line)) {
        detail::dialogue_misuse("DialogueQueue::cut: the line's copies don't fit in text_bytes");
        detail::queue_publish_idle(b);
    }
}

void DialogueQueue::advance() {
    if (block_ == nullptr || !block_->showing) return;
    detail::DialogueBlock& b = *block_;
    if (!b.whole && !b.advance_ends_line && visible_chars() < b.length) {
        b.whole = true;
        return;
    }
    detail::queue_end_shown(b, LineEnd::Advanced);
    b.breath_left = b.breath;
    if (b.count == 0) {
        detail::queue_publish_idle(b);
    } else if (b.breath_left == 0) {
        detail::queue_start_next(b);
    }
}

void DialogueQueue::clear() {
    if (block_ == nullptr) return;
    detail::DialogueBlock& b = *block_;
    const bool any = b.showing || b.count > 0;
    if (b.showing) detail::queue_end_shown(b, LineEnd::Cleared);
    detail::queue_drop_waiting(b);
    b.breath_left = 0;
    if (any) detail::queue_publish_idle(b);
}

void DialogueQueue::update() {
    if (block_ != nullptr) detail::queue_step(*block_);
}

void DialogueQueue::set_paused(bool paused) {
    if (block_ == nullptr || block_->paused == paused) return;
    block_->paused = paused;
    detail::voice_pause(*block_, paused);
}

bool DialogueQueue::paused() const { return block_ != nullptr && block_->paused; }

void DialogueQueue::refresh() {
    if (block_ == nullptr || !block_->showing) return;
    detail::DialogueBlock& b = *block_;
    const detail::LineRecord& r = detail::shown_record(b);
    auto resolve = [&](DialogueText::Kind kind, std::uint32_t key, const char* given) -> const char* {
        if (kind != DialogueText::Kind::Key) return given != nullptr ? given : "";
        const char* t = b.resolver ? b.resolver(key) : nullptr;
        return t != nullptr ? t : "";
    };
    b.text = resolve(r.text_kind, r.text_key, r.text);
    b.speaker = resolve(r.speaker_kind, r.speaker_key, r.speaker);
    b.length = detail::count_reveal_chars(b.text);
}

bool DialogueQueue::idle() const { return block_ == nullptr || (!block_->showing && block_->count == 0); }
bool DialogueQueue::showing() const { return block_ != nullptr && block_->showing; }
bool DialogueQueue::just_started() const { return block_ != nullptr && block_->showing && block_->started; }
std::uint32_t DialogueQueue::id() const { return showing() ? detail::shown_record(*block_).id : 0; }
const char* DialogueQueue::text() const { return showing() ? block_->text : ""; }
const char* DialogueQueue::speaker() const { return showing() ? block_->speaker : ""; }
int DialogueQueue::waiting() const {
    if (block_ == nullptr) return 0;
    return block_->showing ? block_->count - 1 : block_->count;
}
int DialogueQueue::elapsed() const { return showing() ? block_->elapsed : 0; }
int DialogueQueue::total() const { return showing() ? block_->total : 0; }
int DialogueQueue::text_chars() const { return showing() ? block_->length : 0; }

int DialogueQueue::visible_chars() const {
    if (!showing()) return 0;
    const detail::DialogueBlock& b = *block_;
    if (b.whole) return b.length;
    return b.pace == RevealPace::Fixed ? detail::reveal_fixed(b.length, b.elapsed, b.rate)
                                       : detail::reveal_before_end(b.length, b.elapsed, b.total, b.lead);
}

bool DialogueQueue::fully_visible() const { return showing() && visible_chars() >= block_->length; }

} // namespace nnh
