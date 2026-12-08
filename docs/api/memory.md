# memory — tagged allocations, stats, budgets

Header: `<nnh/memory.hpp>` · Design: [architecture/foundation.md](../architecture/foundation.md#memory)

```cpp
#include <nnh/memory.hpp>

NNH_MEM_TAG(level);                                   // once, in one .cpp

void* tiles = nnh::mem::alloc(nnh::MemRegion::Heap, NNH_MEM_TAG_REF(level), 64 * 1024);
void* verts = nnh::mem::alloc(nnh::MemRegion::Linear, NNH_MEM_TAG_REF(level), 16 * 1024, 128);
...
nnh::mem::free(verts);
nnh::mem::free(tiles);
```

## Regions

| `MemRegion` | 3DS | PC simulator |
|-------------|-----|--------------|
| `Heap` | `malloc` heap (`envGetHeapSize()`) | normal heap, not limited |
| `Linear` | GPU-visible heap for textures, vertex and audio buffers (`linearMemAlign`) | emulated, limited to 32 MB (Old 3DS) |
| `Vram` | 6 MB video memory (`vramMemAlign`); **the CPU can't write it** | emulated, limited to 6 MB |

Because Linear and Vram are limited on PC like on an Old 3DS, a game that wouldn't fit on the console runs
out of memory in the simulator too.

## Functions

| Function | |
|----------|-|
| `alloc(region, tag, size, align = 8)` | aligned block (alignment: power of two ≤ 4096); `nullptr` + warning when the region is full |
| `free(p)` | frees; `nullptr` ignored; a pointer not from `alloc` (or freed twice) is a bug (`NNH_VERIFY`) |
| `region_stats(region)` / `tag_stats(tag)` | `MemStats{bytes, peak, count}` |
| `region_capacity(region)` | bytes the system offers (0 = unknown) |
| `set_budget(region, bytes)` | warn once when usage passes `bytes` (default: the capacity); 0 disables |
| `live_allocations()`, `report_leaks()` | leaks; reported automatically at `nnh::shutdown()` in Debug/Development |
| `region_reserved(region)` (experimental) | bytes the platform holds in the region outside `alloc()` (spec 038) |
| `engine_targets_tag()` (experimental) | the engine tag `targets`: `tag_stats()` of it = `region_reserved()` over every region |

Tags: `NNH_MEM_TAG(name)` defines one, `NNH_MEM_TAG_EXTERN(name)` declares it, `NNH_MEM_TAG_REF(name)`
passes it. Up to 47 tags are counted separately (31 before spec 039); more share an "other" slot.

## What each region's stats count

> Experimental in 1.x: `region_reserved()` and `engine_targets_tag()` (spec 038) may change in a minor release
> ([stability.md](stability.md)); the rest of the header is stable.

`region_stats(region)` is the bytes of `alloc()` blocks in the region **plus** `region_reserved(region)`, the bytes the
platform itself holds there (spec 038 FR-13, D71); `peak` adds them too, `count` counts `alloc()` blocks only.

| Region | Counted | Not counted |
|--------|---------|-------------|
| `Heap` | `alloc()` blocks: the engine's tables (events, draw lists, live values, pools, ...) and the game's | `malloc`/`new` outside `alloc()` (the game's own, the C library's, SDL's on the PC; count `new` with `COUNT_NEW`, [profile.md](profile.md#operator-new-experimental)) |
| `Linear` | `alloc()` blocks, every texture (tag `textures`), the font (`font`), sounds (`audio`), meshes, text cache pages | citro2d's and citro3d's own command and vertex buffers |
| `Vram` | `alloc()` blocks and, under the tag `targets`, the render targets: citro2d's screen targets (240 × 400 and 240 × 320, RGBA8 + a 16-bit depth buffer: 1 036 800 bytes) or, with 3D on, the two eye targets (240 × 400, RGBA8 + DEPTH24_STENCIL8) and the bottom one: 1 996 800 bytes | the frame buffers libctru keeps in linear memory (counted nowhere) |

The simulator reports the 3DS's numbers for the targets it simulates (D4), so the overlay's `vram` line reads the same on
the PC and the console. On the console `region_stats(Vram)` used to read 0 before spec 038.

## Costs and rules

- Heap/Linear blocks carry a 16-byte header plus alignment padding; Vram blocks are tracked in a table
  (max 512 live), never touched by the CPU.
- Allocate at load time; don't allocate in per-frame code (constitution V).
- Memory allocated by libraries the engine uses (e.g. citro2d's internal buffers) isn't counted, except
  textures: the engine counts each one under the tag `textures` in `Linear` ([texture.md](texture.md)),
  so they show in stats, budgets and the leak report. The built-in font's texture (64 KB, created at
  `init()`) is tag `font`; the 2D draw list is tag `gfx`, the event bus `events`. Decoded sounds are
  tag `audio` in `Linear`, as are the voice and sound tables on the heap ([audio.md](audio.md)). A text cache's
  block (Heap) and its coverage pages (Linear) are tag `text_cache` ([text-cache.md](text-cache.md)); textures made
  by `create_texture` count under `textures` like loaded ones.
