#include "audio/ogg_pages.hpp"

#include <cstring>

namespace nnh::detail {

namespace {

constexpr std::size_t kHeaderBytes = 27; // "OggS", version, type, granule(8), serial, sequence, crc, count

struct CrcTable {
    std::uint32_t entries[256];
    constexpr CrcTable() : entries{} {
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t r = i << 24;
            for (int bit = 0; bit < 8; ++bit) r = (r & 0x80000000u) ? (r << 1) ^ 0x04C11DB7u : r << 1;
            entries[i] = r;
        }
    }
};
constexpr CrcTable kCrc;

std::uint32_t crc_update(std::uint32_t crc, const unsigned char* bytes, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) crc = (crc << 8) ^ kCrc.entries[((crc >> 24) ^ bytes[i]) & 0xFF];
    return crc;
}

std::uint32_t le32(const unsigned char* p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24;
}

} // namespace

bool read_exact(const ByteSource& source, std::uint64_t offset, void* out, std::size_t n) {
    if (offset > source.size || n > source.size - offset) return false;
    auto* bytes = static_cast<unsigned char*>(out);
    while (n > 0) {
        const std::size_t got = source.read_at(source.context, offset, bytes, n);
        if (got == 0 || got > n) return false;
        bytes += got;
        offset += got;
        n -= got;
    }
    return true;
}

PageParse parse_ogg_page(const unsigned char* bytes, std::size_t n, std::uint64_t offset, std::uint64_t file_size,
                         OggPage& out) {
    if (n < kHeaderBytes) return PageParse::NeedMore;
    if (std::memcmp(bytes, "OggS", 4) != 0 || bytes[4] != 0) return PageParse::Invalid;
    const std::size_t count = bytes[26];
    if (n < kHeaderBytes + count) return PageParse::NeedMore;
    std::size_t body = 0;
    for (std::size_t i = 0; i < count; ++i) body += bytes[kHeaderBytes + i];
    const std::uint64_t size = kHeaderBytes + count + body;
    if (offset > file_size || size > file_size - offset) return PageParse::Invalid;
    out.offset = offset;
    out.size = static_cast<std::uint32_t>(size);
    out.granule = static_cast<std::int64_t>(std::uint64_t(le32(bytes + 6)) | std::uint64_t(le32(bytes + 10)) << 32);
    return PageParse::Ok;
}

bool read_ogg_page(const ByteSource& source, std::uint64_t offset, OggPage& out) {
    unsigned char header[kHeaderBytes + 255];
    if (!read_exact(source, offset, header, kHeaderBytes)) return false;
    if (std::memcmp(header, "OggS", 4) != 0 || header[4] != 0) return false;
    const std::size_t count = header[26];
    if (!read_exact(source, offset + kHeaderBytes, header + kHeaderBytes, count)) return false;
    return parse_ogg_page(header, kHeaderBytes + count, offset, source.size, out) == PageParse::Ok;
}

/// The checksum of a page held whole in memory (its checksum field counts as zeros).
bool page_crc_ok(const unsigned char* page, std::uint32_t size) {
    static const unsigned char kZeros[4] = {};
    std::uint32_t crc = crc_update(0, page, 22);
    crc = crc_update(crc, kZeros, 4);
    crc = crc_update(crc, page + 26, size - 26);
    return crc == le32(page + 22);
}

bool ogg_page_crc_ok(const ByteSource& source, const OggPage& page, unsigned char* scratch, std::size_t scratch_size) {
    if (scratch_size < kHeaderBytes) return false;
    std::uint32_t stored = 0;
    std::uint32_t crc = 0;
    for (std::uint32_t at = 0; at < page.size;) {
        const std::size_t n = page.size - at < scratch_size ? page.size - at : scratch_size;
        if (!read_exact(source, page.offset + at, scratch, n)) return false;
        if (at == 0) { // the checksum field counts as zeros
            stored = le32(scratch + 22);
            std::memset(scratch + 22, 0, 4);
        }
        crc = crc_update(crc, scratch, n);
        at += static_cast<std::uint32_t>(n);
    }
    return crc == stored;
}

std::uint64_t find_ogg_page_before(const ByteSource& source, std::uint64_t from, std::uint64_t frame, unsigned char* window,
                                   std::size_t window_size, std::uint64_t& granule) {
    // `window` holds the file's bytes [start, start + held): none yet.
    std::uint64_t best = 0;
    granule = 0;
    std::uint64_t start = ~std::uint64_t{0};
    std::size_t held = 0;
    for (std::uint64_t at = from; at < source.size;) {
        OggPage page;
        PageParse parsed = at >= start && at < start + held
                               ? parse_ogg_page(window + (at - start), held - static_cast<std::size_t>(at - start), at,
                                                source.size, page)
                               : PageParse::NeedMore;
        if (parsed == PageParse::NeedMore && start != at) { // the header isn't all in the window: a window from it
            const std::uint64_t left = source.size - at;
            held = left < window_size ? static_cast<std::size_t>(left) : window_size;
            start = at;
            if (!read_exact(source, at, window, held)) break;
            parsed = parse_ogg_page(window, held, at, source.size, page);
        }
        if (parsed != PageParse::Ok) break;
        if (page.granule >= 0) {
            if (static_cast<std::uint64_t>(page.granule) > frame) break;
            best = at;
            granule = static_cast<std::uint64_t>(page.granule);
        }
        at += page.size;
    }
    return best;
}

std::uint64_t ogg_last_granule(const ByteSource& source, unsigned char* scratch, std::size_t scratch_size) {
    // Search backwards, one scratch-sized window at a time, for "OggS" starting a valid page.
    std::uint64_t end = source.size;
    while (end >= 4) {
        const std::uint64_t start = end > scratch_size ? end - scratch_size : 0;
        const std::size_t n = static_cast<std::size_t>(end - start);
        if (!read_exact(source, start, scratch, n)) return 0;
        for (std::size_t i = n - 3; i-- > 0;) {
            if (std::memcmp(scratch + i, "OggS", 4) != 0) continue;
            OggPage page;
            const std::uint64_t at = start + i;
            const PageParse parsed = parse_ogg_page(scratch + i, n - i, at, source.size, page);
            if (parsed == PageParse::Invalid) continue;
            if (parsed == PageParse::Ok && page.size <= n - i) { // the whole page is in the window: no read at all
                if (page.granule >= 0 && page_crc_ok(scratch + i, page.size)) return static_cast<std::uint64_t>(page.granule);
                continue;
            }
            if (read_ogg_page(source, at, page) && page.granule >= 0 && ogg_page_crc_ok(source, page, scratch, scratch_size)) {
                return static_cast<std::uint64_t>(page.granule);
            }
            // The checks reused the scratch window: read it again before searching on.
            if (!read_exact(source, start, scratch, n)) return 0;
        }
        if (start == 0) break;
        end = start + 3; // overlap so a capture pattern across windows is still found
    }
    return 0;
}

} // namespace nnh::detail
