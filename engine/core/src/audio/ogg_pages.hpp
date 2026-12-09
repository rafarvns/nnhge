#pragma once
// Ogg page headers (spec 008), read straight from a ByteSource: the file's length (last page) and the
// page to start from when seeking. Bounded: a page must lie inside the source. Used by ogg_reader.

#include <cstddef>
#include <cstdint>

#include "audio/ogg_reader.hpp"

namespace nnh::detail {

struct OggPage {
    std::uint64_t offset = 0;
    std::uint32_t size = 0;   ///< header + lacing + body
    std::int64_t granule = -1; ///< frames decoded by the end of this page; -1 = no packet ends here
};

/// Reads `n` bytes at `offset`; false on failure or if they don't all exist.
bool read_exact(const ByteSource& source, std::uint64_t offset, void* out, std::size_t n);

/// The page header at `offset`. @return false if there isn't a well-formed page that fits in the source.
bool read_ogg_page(const ByteSource& source, std::uint64_t offset, OggPage& out);

enum class PageParse : std::uint8_t { Ok, NeedMore, Invalid };
/// The page header at the start of `bytes` (`n` bytes of the file from `offset`; the file has `file_size` bytes), with
/// read_ogg_page's rules. NeedMore: `bytes` ends inside the header (the page may still be well formed).
PageParse parse_ogg_page(const unsigned char* bytes, std::size_t n, std::uint64_t offset, std::uint64_t file_size,
                         OggPage& out);

/// Whether the page's checksum matches its bytes (read through `scratch`).
bool ogg_page_crc_ok(const ByteSource& source, const OggPage& page, unsigned char* scratch, std::size_t scratch_size);

/// The last page from `from` on whose granule is at most `frame` (0 if none), scanning the pages in windows of
/// `window_size` (>= 282: the largest page header) bytes read into `window`; its granule goes to `granule`. The scan
/// stops at a page that isn't well formed, the end of the source or a failed read.
std::uint64_t find_ogg_page_before(const ByteSource& source, std::uint64_t from, std::uint64_t frame, unsigned char* window,
                                   std::size_t window_size, std::uint64_t& granule);

/// Granule of the last complete page with a valid checksum and a granule: the file's length in frames.
/// 0 if there is none.
std::uint64_t ogg_last_granule(const ByteSource& source, unsigned char* scratch, std::size_t scratch_size);

} // namespace nnh::detail
