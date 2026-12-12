# Third-party code

NNHGE vendors a few single-file libraries, unmodified and pinned, in `third_party/<name>/` (each with a `README.md`
giving the upstream, commit, SHA-256 and licence, and its own `CMakeLists.txt`). Nothing else is downloaded at build
time except SDL 3 for the simulator ([cmake.md](cmake.md)). Adding one needs the maintainer's approval (constitution:
no new dependencies without it).

| Library | Version (commit) | Used by | Where it runs | Fuzzed by |
|---------|------------------|---------|---------------|-----------|
| [stb_vorbis](../../third_party/stb_vorbis/README.md) | v1.24 (`nothings/stb` `9f755b6`) | Ogg music and sounds (spec 008), linked into `nnh::core` | every game that plays Ogg | `fuzz_audio_*` (tests/fuzz) |
| [stb_truetype](../../third_party/stb_truetype/README.md) | v1.28 (`9f755b6`) | `nnh-assetc font`: rasterising TTF/OTF (spec 029) | the developer's machine only | `fuzz_assetc_ttf`, behind `ttf_check.cpp` |
| [stb_image](../../third_party/stb_image/README.md) | v2.32 (`9f755b6`), PNG only, no stdio | `nnh-assetc font`: BMFont pages (spec 029) | the developer's machine only | `fuzz_assetc_png_pages` |
| [Ryu](../../third_party/ryu/README.md) | `f2s` only, `ulfjack/ryu` `4c0618b` (BSL-1.0) | shortest round-trip float text for live values (spec 030), in `nnh::core` and the `nnh` tool | Debug/Development games that call `live::`, and the developer's machine | `live_float_text_exhaustive` (all 2^32 floats), `fuzz_live_remote` |

## Rules

- **Unmodified**: configuration goes in the one `.c` file that defines the implementation (`STBI_ONLY_PNG`, assertions
  off), never in the header.
- **Warnings off, determinism on**: each is an object library with warnings disabled and `-ffp-contract=off`
  (`/fp:precise` under MSVC), so converted assets have the same bytes on every compiler and host.
- **Untrusted input goes through our own checks first** (constitution X): stb_truetype does no range checking, so
  `tools/assetc/src/ttf_check.cpp` validates every offset it will follow; `png_pages.cpp` checks sizes before and after
  stb_image decodes.
- **Host-only libraries never reach a game**: stb_truetype and stb_image are linked into `nnh-assetc` only; a
  3ds-release game has no `stbtt_`/`stbi_` symbol (checked by the link probes of plan 029, stage 8).

## Updating one

1. Download the file at a pinned commit of the upstream; record the commit, version and SHA-256 in its `README.md`.
2. Rebuild and run `nnh_tests`/`nnh_assetc_tests` and the goldens that depend on it: for the font libraries, the
   `font_fixtures_golden` ctest (a changed rasteriser changes the fixtures' checksums: review the difference, then
   record them with `-DRECORD=1`, see `tests/data/fonts/golden.cmake`) and the localization example's self-check.
3. Run the library's libFuzzer target for 10 minutes under ASan/UBSan on the build VM ([cmake.md](cmake.md)).

## What the release packages contain (spec 034)

The audit behind each package's `NOTICES.txt` (`scripts/release/data/`), redone at every release (a line of the
[release checklist](../process/releasing.md)). `build_nnh.sh` and `build_3ds.sh` refuse to pack without the notices.

| Package | Linked code | Licence obligations |
|---------|-------------|---------------------|
| `nnh-X.Y.Z-windows-x64.zip` | NNHGE (zlib), Ryu (BSL-1.0), libstdc++/libgcc (GPLv3 + GCC Runtime Library Exception 3.1), MinGW-w64 CRT (public domain / ZPL 2.1) and winpthreads (MIT-style), all static; only Windows system DLLs | winpthreads' copyright and permission notice (reproduced); Ryu's notice (not required in object code, reproduced anyway); the runtime exception needs no notice |
| `nnh-X.Y.Z-linux-x64.tar.gz` | NNHGE, Ryu, libstdc++/libgcc static (`NNH_TOOL_STATIC_RUNTIME`); glibc from the system | as above, without MinGW |
| `nnhge-X.Y.Z-3ds.zip` | NNHGE, libctru, citro2d, citro3d (zlib), newlib (BSD-style, COPYING.NEWLIB), devkitARM's libstdc++/libgcc (runtime exception), stb_vorbis (public domain option) | newlib's notices: referenced with the file that holds them; zlib needs none in binaries (credited) |

**Assets inside the 3DS programs** (2026-11-28 audit: every media file of `examples/`, `apps/`, the `nnh new` template
and `tests/consumer`): each is made by a script next to it — `examples/<name>/art/make_*.py`, `examples/audio/make_*.py`,
`examples/transitions/art/make_music.py`, `examples/models/art/make_models.py`, `examples/localization/art/make_hud_font.py`
(the reload example's `fonts/hud.fnt` and `hud_0.png` are byte-identical copies of the localization example's), the
template's `tools/nnh/make_template_player.py` and `tests/data/sounds/make_sounds.py`, the consumer project's copies of
`tests/data/` fixtures (`make_fixtures.py`) — under the zlib licence, except the localization example's font *NNHGE
Example Sans JP* (a subset of Noto Sans JP, SIL Open Font License 1.1, its licence packed with the game:
[fonts/README.md](../../examples/localization/fonts/README.md)). NNH Link has no assets (the built-in font). No Nintendo
material.

The 1.0.0-rc.1 audit (2026-12-11) found the same picture: the sounds added since (the audio example's speech lines,
wind, `memory.ogg` and bench tracks, the dialogue example's voices) are made by `examples/audio/make_sounds.py` and
`examples/dialogue/make_sounds.py`; the rail example's models and `art/ship.png` are byte-identical copies of the models
example's, and the text example's fonts (with the OFL licence file) of the localization example's; stb_vorbis is still
unmodified (core's `stb_vorbis_unit.c` includes it), and no library was added.
