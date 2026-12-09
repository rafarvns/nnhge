# checksum — a checksum of game state

Header: `<nnh/checksum.hpp>` · Spec: [037](../../specs/037-deterministic-logic-kit/spec.md) ·
Plan: [037](../../specs/037-deterministic-logic-kit/plan.md) · Decision: D58 ([decisions.md](../architecture/decisions.md)) ·
Example: [`examples/determinism`](../../examples/determinism/main.cpp)

**Experimental in 1.x** ([stability](stability.md#experimental-in-1x)): the names and the fold rules may change in a
minor release.

`nnh::Checksum` folds values, in order, into 32 bits, and `nnh::hex8` prints them as the eight hex digits a `.nnhs`
script compares between a PC run and a console run. This is what the engine's examples print (`sum 6056F862`). No
allocation, no global state. Rules for the whole game: [determinism guide](../guides/determinism.md).

```cpp
#include <nnh/checksum.hpp>

struct Ship { nnh::Vec2 position; float heading; int shields; bool alive; };
constexpr void nnh_checksum_feed(nnh::Checksum& c, const Ship& s) {   // next to Ship, in its namespace
    c.add(s.position).add(s.heading).add(s.shields).add(s.alive);
}

nnh::Checksum sum;
sum.add(frame).add(ship).add(score);
NNH_LOG_INFO(game, "sum %s", nnh::hex8(sum.value()).text);            // sum 6056F862
```

## The sum

FNV-1a, 32 bits: the sum starts at `811C9DC5`; for each byte, `sum = (sum ^ byte) * 16777619`. Every value is fed as
its **little-endian** bytes, on every system. The order of the `add` calls matters: another order, another sum. A
`Checksum` is 4 bytes; `add` returns the checksum, so calls chain. Test vector: `add_bytes("a", 1)` gives `E40C292C`.

| Member | What |
|--------|------|
| `add(value)` | folds one value by the table below; `constexpr` |
| `add_bytes(data, size)` | folds `size` bytes as they are (a string, a packed buffer) |
| `value()` | the 32-bit sum so far |

## What `add` folds

| Type | Folded as |
|------|-----------|
| `bool`, enums, integers of any size | **by value**: 4 bytes when the value fits in 32 bits (signed types: in the `int32` range, sign-extended), else 8 bytes. So `bool`, `short`, `int`, `std::size_t` and `std::int64_t` holding 5 give one sum; an enum folds as its underlying integer |
| plain `char` | as `unsigned char` (it is signed on x86 and unsigned on ARM) |
| `float` | its 4 bytes (the bits) |
| `double` | its 8 bytes |
| any NaN | one value: `7FC00000` for `float`, `7FF8000000000000` for `double` |
| `long double` | refused at compile time: its size differs between systems; cast to `double` |
| `nnh::Vec2` | `x`, then `y` (a feed function in this header) |
| `nnh::Vec3`, `nnh::Quat` | with [`<nnh/logic3d.hpp>`](logic3d.md) included: `x y z`, `x y z w` |
| any other type | through its feed function (next section); without one, a compile error |

- **`-0.0f` and `0.0f` are different inputs** (their bits differ), although they compare equal. Where the sign of
  a zero could be an accident, settle it in the logic (store `0.0f` when a value lands), not in the checksum.
- **Every NaN folds as one value** because a NaN's bits differ between the PC and the console
  ([floats.md](floats.md#what-the-promise-covers)).
- **`long` and `std::size_t` need no cast.** `long` has 32 bits on the 3DS and on Windows and 64 on Linux;
  `std::size_t` has 32 bits on the 3DS and 64 on a PC. Integers fold by value, not by the size of their type, so
  `sum.add(items.size())` gives the same sum everywhere. (The price: an 8-byte value that fits in 32 bits followed by
  another value folds like two 4-byte values; a sum is a check, not an encoding.)
- **`add_bytes(p, 4)` of an `int`'s bytes** gives the same sum as `add` of that `int` on a little-endian system (the PC
  and the 3DS both are). Never pass a struct with padding to `add_bytes`: padding bytes are not defined.

## Your own types: the feed function

`add` takes a type of yours when a function `nnh_checksum_feed(nnh::Checksum&, const T&)` exists in the type's
namespace (it is found by argument-dependent lookup). It feeds the members one by one, in a fixed order:

```cpp
namespace game {

struct Enemy {
    nnh::Vec2 position;
    std::int16_t hp;
    bool awake;          // padding follows: the struct cannot be folded as bytes
    float cooldown;
};

constexpr void nnh_checksum_feed(nnh::Checksum& c, const Enemy& e) {
    c.add(e.position).add(e.hp).add(e.awake).add(e.cooldown);
}

std::uint32_t state_sum(std::uint32_t frame, const Enemy* enemies, int count) {
    nnh::Checksum sum;
    sum.add(frame).add(count);
    for (int i = 0; i < count; ++i) sum.add(enemies[i]);   // finds game::nnh_checksum_feed
    return sum.value();
}

} // namespace game
```

A struct without a feed function does not compile. The error says:

```
nnh::Checksum: feed its members one by one: write nnh_checksum_feed(nnh::Checksum&, const T&) in the type's namespace (a struct's padding bytes cannot be folded)
```

The same error stops pointers and arrays: fold what they point to, element by element.

## Printing: `hex8`

```cpp
struct Hex8 { char text[9]; };                  // eight upper-case hex digits and a terminating 0
constexpr Hex8 hex8(std::uint32_t value);       // hex8(0x1A).text is "0000001A"
```

Use it in the log call itself: `NNH_LOG_INFO(game, "sum %s", nnh::hex8(sum.value()).text)`.

## With test scripts

Log a sum line every N frames, run the game in the simulator, and copy the lines into the script's `expect` lines;
the console run must then print the same lines ([testing on the console](../guides/testing-on-the-console.md#checking-that-the-console-plays-like-the-pc)):

```
expect "sum 6056F862" 60
```

What belongs in the sum is the **logic's state**: positions, velocities, timers, generator states
(`sum.add(rng.state)`), step counts. Values made for drawing — anything from `blend` or `Stepped<T>::at`
([step-clock.md](step-clock.md#drawing-between-steps)) — stay out.

## Misuse / defined results

| Call | Result |
|------|--------|
| `add` of a struct, pointer or array without a feed function | compile error (the text above) |
| `add` of a `long double` | compile error (a deleted function) |
| `add_bytes(p, 0)` | nothing folded |
| `add` of `long`, `std::size_t` or plain `char` | the same sum on every system (folded by value) |
| a new `Checksum` with nothing added | `value()` is `811C9DC5` |

## Cost

4 bytes; four multiplies per 32-bit value. On the Old 3DS 1,000 `Checksum::add(float)` take 0.40 ms
on average (worst 0.48 ms; `examples/determinism` bench, Old 3DS XL, Development build, 2026-12-08, line `checksum1000`); budget 0.50 ms, accepted by the maintainer
on 2026-12-09 over the spec's 0.1 ms target.

## Example

[`examples/determinism`](../../examples/determinism/determinism_scene.cpp) logs
`determinism: frame N sum XXXXXXXX` every 60 frames: a sum of the frame, the world's steps, the ship, the cursor, the
tweened pulse, the generator's state, the clock and every spark.
