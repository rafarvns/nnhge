// The sound-facts fuzz target (spec 035 FR-9, AC-7, constitution X): the bounded facts reader on arbitrary bytes, whole
// and cut. It must never read outside the file, read more than its bound, or accept facts load_sound couldn't hold.

#include <cstdlib>
#include <cstring>

#include "audio/sound_facts.hpp"
#include "fuzz_targets.hpp"

namespace nnh::fuzz {

namespace {

struct Strict {
    const std::uint8_t* data;
    std::size_t size;
    std::size_t asked;
};

std::size_t read_strict(void* context, std::uint64_t offset, void* out, std::size_t n) {
    auto* s = static_cast<Strict*>(context);
    if (offset >= s->size || n > s->size - offset) std::abort(); // the reader asked past the end
    s->asked += n;
    std::memcpy(out, s->data + offset, n);
    return n;
}

void check(const std::uint8_t* data, std::size_t size) {
    Strict s{data, size, 0};
    const auto facts = detail::read_sound_facts({&s, size, read_strict});
    // Bounded: the WAV headers (64 chunks, a fmt payload) or an Ogg file's first page and last page window (each page
    // read at most a few times for its checksum).
    if (s.asked > 8 * detail::kMaxOggPageBytes + 64 * 1024) std::abort();
    if (!facts) return;
    const SoundInfo& f = facts.value();
    if (f.frames == 0 || (f.channels != 1 && f.channels != 2) || f.rate < 8000 || f.rate > 48000) std::abort();
    if (f.bytes != static_cast<std::size_t>(std::uint64_t{f.frames} * static_cast<std::uint64_t>(f.channels) * 2) &&
        f.bytes != static_cast<std::size_t>(-1)) {
        std::abort();
    }
    if (!(f.seconds > 0.0f)) std::abort();
}

} // namespace

int sound_facts_target(const std::uint8_t* data, std::size_t size) {
    check(data, size);
    check(data, size / 2);
    if (size > 0) check(data, size - 1);
    return 0;
}

} // namespace nnh::fuzz
