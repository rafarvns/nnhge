#pragma once
/// @file nnh/platform/assets.hpp
/// Platform contract — the game's read-only assets (spec 007). Implemented by every platform library,
/// called only by nnh::core. Not for games. See docs/architecture/platforms.md.
///
/// Core calls these only with paths that passed its rules (relative, '/'-separated, no dot segments,
/// portable characters) and that are listed in the asset index, so a platform needs no checks of its
/// own beyond opening and reading the file.

#include <cstddef>
#include <cstdint>

namespace nnh::platform {

/// Makes the assets readable (3DS: mount the romfs; PC: find the assets folder next to the program).
/// @return false if the game has no assets. Called once by nnh::init().
bool assets_mount();

/// Undoes assets_mount() (nnh::shutdown()). Safe if mounting failed.
void assets_unmount();

/// Size in bytes of an asset. @return false if it can't be opened.
bool asset_size(const char* path, std::size_t& out);

/// Reads a whole asset into `buffer` (`capacity` >= its size). @return false on any failure; `read`
/// receives the bytes read. Load time only.
bool asset_read(const char* path, void* buffer, std::size_t capacity, std::size_t& read);

/// An asset opened for reading in pieces (0 = none). Music streams from one (spec 008).
using AssetStream = std::uintptr_t;

/// Opens an asset to read parts of it while the game runs. @return false if it can't be opened.
bool asset_open(const char* path, AssetStream& out);

/// Reads up to `size` bytes at `offset` (< the asset's size) into `buffer`. @return false on failure;
/// `read` receives the bytes read (fewer only at the end of the asset). Must not allocate.
bool asset_read_at(AssetStream stream, std::uint64_t offset, void* buffer, std::size_t size, std::size_t& read);

/// Closes a stream from asset_open() (or asset_open_shared(), reload_stream_open()). A stream that reads ahead stops
/// first: when this returns, the platform no longer touches the memory asset_read_ahead() was given.
void asset_close(AssetStream stream);

// ---- Read-ahead (D75) -----------------------------------------------------------------------------------------------
// A hint for a stream read mostly in order (streamed music): the platform may read the file ahead of the reads, into
// memory core gives it, so that a read that goes on where the previous one ended is copied from memory instead of
// waiting on the storage inside a frame (the 3DS: a thread; a read call costs 6-10 ms on an Old 3DS whatever its size).
// It never changes what asset_read_at() returns: the same bytes, the same `read` and the same result for the same calls,
// with or without it (a read the platform doesn't hold, a seek elsewhere, a read error of the read-ahead: it reads the
// file then, as without the hint). It assumes the file doesn't change while the stream is open (the romfs is
// read-only; a received hot-reload file is a new file). Only core's music streaming asks for it.

/// What core expects to read: from `next` on (the read-ahead starts there at once), and for a looping track, after
/// reading up to `end`, from `restart` (a WAV's data end and loop point; an Ogg file's end and its loop page).
/// `end` <= `restart` (the default): no wrap, the read-ahead stops at the file's end.
struct ReadAheadPlan {
    std::uint64_t next = 0;
    std::uint64_t end = 0;
    std::uint64_t restart = 0;
};

/// Bytes of memory asset_read_ahead() wants per stream (the 3DS: 64 KB, two 32 KB chunks); 0 if this platform doesn't
/// read ahead (the PC: the disk is fast and the file cache warm), then core doesn't ask. Constant while the program runs.
std::size_t asset_read_ahead_bytes();

/// Asks the platform to read `stream` ahead of its asset_read_at() calls, into `memory` (`bytes`, 16-byte aligned: a
/// platform may decline other memory; core's, untouched by core until asset_close(stream) returns). Load time (it may
/// start a thread the first time, and set aside memory for the byte check).
/// @return false if the platform declines (no read-ahead, too little or misaligned memory, too many streams already, a
/// stream already reading ahead, a thread that can't start; last_error() says why): the stream reads as before and core
/// may free `memory`.
bool asset_read_ahead(AssetStream stream, void* memory, std::size_t bytes, const ReadAheadPlan& plan);

/// What read-ahead did since the platform started (every stream; the platform's shutdown sets them back to zero, so core
/// diffs two reads): reads copied from memory (`hits`; `waits` of them first waited for a read-ahead read in flight),
/// reads that went to the file (`misses`), the platform's own read-ahead reads (`fills`), and with the byte check on,
/// hits read again from the file (`checked`) and of them those whose bytes differed (`mismatches`). All zero on a
/// platform without read-ahead.
struct ReadAheadCounts {
    std::uint32_t hits = 0;
    std::uint32_t waits = 0;
    std::uint32_t misses = 0;
    std::uint32_t fills = 0;
    std::uint32_t checked = 0;
    std::uint32_t mismatches = 0;
};
ReadAheadCounts asset_read_ahead_counts();

/// The byte check, a Debug/Development aid (core calls it only there): for the streams hinted while it is on, the
/// platform reads each hit's bytes again from the file, after the copy, and compares them (`checked`, `mismatches`).
/// It doubles the reads of those streams; off at start and after shutdown.
void asset_read_ahead_check(bool on);

} // namespace nnh::platform
