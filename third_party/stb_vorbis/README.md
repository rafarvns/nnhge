# stb_vorbis

Ogg Vorbis decoder used by the engine's music and sound loading (spec 008).

| | |
|-|-|
| Upstream | <https://github.com/nothings/stb> — `stb_vorbis.c` |
| Version | v1.24, commit `9f755b604db3492df2cbeb39bf84b81e3e3932e3` (2026-11-12) |
| SHA-256 | `b52cf518355f7b2d181f18b97b812f361ffeb26299d935c8cf29e842401d60a6` |
| License | public domain (Unlicense) or MIT, at the user's choice — NNHGE uses the public-domain option, so games ship no notice |
| Changes | none: the file is unmodified |

Built as its own object library (`nnh_stb_vorbis`, defined in `engine/core/CMakeLists.txt`) from
`engine/core/src/audio/stb_vorbis_unit.c`, an engine-owned file that includes the unmodified `stb_vorbis.c` (this
folder is on its include path) and adds two functions that need the decoder's private fields: going back to the first
audio packet in push-data mode without parsing the headers again (what `stb_vorbis_seek_start()` does for the pull
API; a music loop to frame 0 uses it). It is compiled with the push-data API only
(`STB_VORBIS_NO_PULLDATA_API`, which also removes stdio), compiler warnings off, and linked into
`nnh::core`. Core includes it through `engine/core/src/audio/stb_vorbis_api.hpp` and gives it a fixed
memory arena, so it never calls `malloc`. In sanitizer builds UBSan's `shift-base` check is off for this
file only: it computes Ogg checksums with `byte << 24` on `int` (undefined in C, correct on GCC and
Clang); all other checks, and ASan, cover it.

To update: download the new `stb_vorbis.c` at a pinned commit, update the table above, run the audio
tests and the `ogg` fuzz target (constitution X; `docs/architecture/security.md`). Then re-check
`nnh_stb_vorbis_rewind_pushdata()` in `engine/core/src/audio/stb_vorbis_unit.c` against the new `vorbis_init()`,
`start_decoder()` and `stb_vorbis_flush_pushdata()`: it resets the fields they set, by name, so a new field or a changed
start-up state must be reset there too (the tests `ogg_seek_to_the_start_reads_no_header_again` and
`ogg_rewind_defers_the_start_discard_like_a_fresh_open` compare a rewind with a fresh open).
