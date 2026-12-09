# random — seeded random numbers and a stateless hash

Header: `<nnh/random.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D58 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the sequences may change in a
minor release. The sequences are frozen by the changelog entry that declares this header stable.

Random numbers for game logic that are the same on the PC and the 3DS: `nnh::Random`, a 16-byte generator value, and
`nnh::hash`, a pure function of a seed and up to three integers. Both use integers only inside, so a seed gives the
same numbers with every compiler and optimisation level. No global state, no allocation, no libm; the header includes
only `<cstdint>`. Everything is `constexpr`. Rules for the whole game: [determinism guide](../guides/determinism.md).

```cpp
#include <nnh/random.hpp>

nnh::Random rng{1234};                                // the same seed, the same game
const int drop = rng.range(1, 6);                     // 1..6, each as likely
const float angle = rng.range(0.0f, 6.2831855f);      // [0, 2π)
if (rng.chance(0.25f)) spawn_bonus();
const float twinkle = nnh::hash_unit(seed, star, frame / 30);   // no generator per star
```

## `Random`

`Random` is M. E. O'Neill's `pcg32` (PCG XSH-RR 64/32): `state = state * 6364136223846793005 + inc`, and the output is
made from the old state (xor-shift 18, shift 27, rotate by the top 5 bits). A stream has 2⁶⁴ numbers; there are 2⁶³
streams.

| Member | Answer | Draws |
|--------|--------|-------|
| `Random(seed = 0, stream = 0)` | the reference seeding (`inc = (stream << 1) \| 1`): the same seed and stream give the same numbers | — |
| `next()` | the next 32 bits | 1 |
| `below(n)` | a whole number in [0, n), each as likely: an index to pick from `n` things | usually 1 |
| `range(int lo, int hi)` | a whole number in the **closed** range [lo, hi], each as likely | usually 1 |
| `unit()` | a float in [0, 1): the top 24 bits × 2⁻²⁴, exact; never 1 | 1 |
| `range(float lo, float hi)` | a float in the **half-open** range [lo, hi) | 1 |
| `chance(p)` | `unit() < p`: true with probability `p` | 1 |
| `sign()` | −1.0f or +1.0f, each as likely | 1 |
| `state`, `inc` | the generator's two 64-bit words, public | — |

- **No modulo bias.** `below` multiplies the 32 bits by `n` and takes the high half, rejecting the few values that
  would make some answers more likely. Now and then that costs a second draw; how many draws a call makes is itself
  part of the sequence, so it is the same everywhere.
- **Saving.** `Random` is 16 bytes and trivially copyable. A copy continues the same sequence. To save a generator,
  store `state` and `inc`; to restore it, write both back.
- **Streams.** Two generators with the same seed and different streams give unrelated sequences. Use one generator per
  purpose (drops, enemy patterns, effects), so that a new draw in one place does not shift the numbers of another.
- **The engine's own streams are separate.** Particles and camera shake keep their private generators: nothing a
  game draws here changes what the engine draws, and the reverse (FR-4).

### Draw into named variables

The order in which a compiler evaluates function arguments is its own choice. `spawn(rng.next(), rng.next())` may give
the two numbers in either order, so the result can differ between compilers. Draw into named variables, one statement
each, or use a braced list, whose elements are evaluated left to right:

```cpp
const float vx = rng.range(-3.0f, 3.0f);
const float vy = rng.range(-3.0f, 3.0f);
spark.velocity = {vx, vy};
// also ordered: nnh::Vec2 v{rng.range(-3.0f, 3.0f), rng.range(-3.0f, 3.0f)};
```

## `hash` and `hash_unit`

```cpp
constexpr std::uint32_t hash(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0);
constexpr float hash_unit(std::uint32_t seed, std::uint32_t a, std::uint32_t b = 0, std::uint32_t c = 0);
```

"The value for star 17 on frame 2400" without keeping a generator per star: the same inputs give the same number, and
nothing is kept between calls. `hash_unit` is the same number as a float in [0, 1) (the top 24 bits × 2⁻²⁴).

The formula, with γ = `0x9E3779B9` and `m(x)` the integer mix "xor-shift 16, × `0x7FEB352D`, xor-shift 15,
× `0x846CA68B`, xor-shift 16":

```
h = m(seed + γ)
h = m(h ^ a)
h = m((h + γ) ^ b)
h = m((h + γ) ^ c)
```

So `hash(s, a)` is `hash(s, a, 0, 0)`, and `hash(s, a, b)` is `hash(s, a, b, 0)`.

## Reference values

The engine's tests hold these on every host compiler and (through the example's self-check) on the 3DS.

| Call | Values |
|------|--------|
| `Random(42, 54)`, six `next()` | `A15C02B7 7B47F409 BA1D3330 83D2F293 BFA4784B CBED606E` (the published `pcg32` demo output) |
| `Random()` (seed 0, stream 0), two `next()` | `E4C14788 379C6516` |
| `hash(1, 17)` | `49BDFA58` |
| `hash(1, 17, 2400)` | `184B24E2` |
| `hash(0, 0)` | `A2A56991` |

While the header is experimental these sequences may still change; a game that stores seeds in save files or replays
should expect to re-record them until the header is declared stable.

## Misuse / defined results

| Call | Result |
|------|--------|
| `below(0)` | 0; nothing is drawn |
| `range(lo, hi)` with `hi < lo` (integers) | `lo`; nothing is drawn |
| `range(INT32_MIN, INT32_MAX)` | works: the whole 32-bit range, one draw |
| `range(lo, hi)` with `hi <= lo` (floats) | `lo`; one draw is still made |
| `range(lo, hi)` (floats) where rounding would give `hi` | `lo` (about once in 2²⁴ draws at most) |
| `chance(p)` with `p <= 0` / `p >= 1` | never / always; one draw is still made |
| `inc` set to an even number by hand | not a valid stream: always restore the `inc` that was saved |

Nothing here asserts or logs.

## Cost

`Random` is 16 bytes in the game's own memory; `hash` keeps nothing. A draw is one 64-bit multiply and a few shifts.
On the Old 3DS 1,000 `Random::next()` take 0.095 ms on average (worst 0.174 ms; `examples/determinism` bench, Old 3DS XL, Development build, 2026-12-08, line
`random1000`); budget 0.12 ms, accepted by the maintainer on 2026-12-09 (`DETERMINISM_DEMO=bench` in the example
measures it).

## Example

[`examples/determinism`](../../examples/determinism/main.cpp): the star field takes each star's place and twinkle from
`hash` ([star_field.cpp](../../examples/determinism/star_field.cpp)), and the burst of sparks draws its velocities and
lifetimes from a `Random` ([determinism_scene.cpp](../../examples/determinism/determinism_scene.cpp)). The generator's
`state` is part of the state checksum ([checksum.md](checksum.md)).
