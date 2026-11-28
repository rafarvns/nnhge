# version — the engine's version

Header: `<nnh/version.hpp>` · Spec: [034](../../specs/034-versions-and-releases/spec.md) ·
Plan: [034](../../specs/034-versions-and-releases/plan.md) · Decision: [D57](../architecture/decisions.md) ·
What the version promises: [stability.md](stability.md) · Changes: [CHANGELOG.md](../../CHANGELOG.md)

The engine has one version, [SemVer 2.0.0](https://semver.org/) `MAJOR.MINOR.PATCH` with an optional label, written in
one place: the five `NNH_VERSION_*` lines of `<nnh/version.hpp>`. CMake reads them before `project()`
(`cmake/nnh_version_read.cmake`), so the C++ values, the CMake variables, `nnh --version` and the release file names
always agree. The header includes nothing, is the same on every system, and everything in it is `constexpr`: it
allocates nothing and adds nothing to a Release binary that doesn't use it.

| Label | Means | Example |
|-------|-------|---------|
| `""` | a release | `1.0.0` |
| `rc.N` (N ≥ 1) | a release candidate | `1.0.0-rc.1` |
| `dev` | a build of `main` between releases: never a release | `1.1.0-dev` |

## In C++

| Name | Value |
|------|-------|
| `NNH_VERSION_MAJOR`, `NNH_VERSION_MINOR`, `NNH_VERSION_PATCH` | the numbers (minor and patch below 1000) |
| `NNH_VERSION_LABEL` | `""`, `"rc.N"` or `"dev"` |
| `NNH_VERSION_STRING` | `"1.0.0-rc.1"`: the numbers, then `-label` when there is one |
| `NNH_VERSION_OF(major, minor, patch)` | `major * 1000000 + minor * 1000 + patch`: one comparable integer |
| `NNH_VERSION` | this engine as that integer (the label left out) |
| `nnh::Version` / `nnh::version()` | `{major, minor, patch, label}` |
| `nnh::version_string()` | `NNH_VERSION_STRING` |
| `nnh::version_number()` | `NNH_VERSION` |
| `nnh::version_at_least(major, minor, patch)` | this engine is that version or later |

```cpp
#include <nnh/version.hpp>

#if NNH_VERSION >= NNH_VERSION_OF(1, 2, 0)
    // code that needs an API added in 1.2
#endif

static_assert(nnh::version_at_least(1, 0, 0), "this game needs NNHGE 1.0 or later");
nnh::gfx::draw_text(nnh::Screen::Bottom, {4, 228}, nnh::version_string()); // a credits line: "1.0.0-rc.1"
```

The label is not part of `NNH_VERSION`: `1.0.0-rc.1` and `1.0.0` compare equal (pre-releases are outside the
stability promise). `<nnh/nnh.hpp>` includes the header.

## In CMake

After the engine is added (`FetchContent_MakeAvailable(nnhge)` or `add_subdirectory`), every folder of a game project
sees:

| Variable | Example |
|----------|---------|
| `NNHGE_VERSION` | `1.0.0` (numbers only, so `VERSION_LESS` works) |
| `NNHGE_VERSION_MAJOR`, `_MINOR`, `_PATCH` | `1`, `0`, `0` |
| `NNHGE_VERSION_LABEL` | `rc.1` |
| `NNHGE_VERSION_STRING` | `1.0.0-rc.1` |

```cmake
if(NNHGE_VERSION VERSION_LESS 1.1)
    message(FATAL_ERROR "mygame needs NNHGE 1.1 or later (found ${NNHGE_VERSION_STRING})")
endif()
```

## In the log

Debug and Development builds log one line at start, right before `started "..."`, so a console log or a bug report
always says which engine ran:

```
[f0        0.000s] I app    NNHGE 1.0.0-rc.1 (Development)
```

Release builds log nothing (`scripts/check_release_strings.sh` checks the format is absent).

## Deprecating an API

`NNH_DEPRECATED("message")` is the standard `[[deprecated]]` attribute: every supported compiler (GCC, clang, MSVC,
devkitARM) warns at each use with the message, which names the replacement and the release that removes it. It goes
where the attribute goes:

```cpp
NNH_DEPRECATED("use draw_text(screen, at, text, options); removed in 2.0") void draw_text_old(const char* text);
struct NNH_DEPRECATED("use SpriteDesc; removed in 2.0") OldSpriteDesc { int w = 0; };
enum class Mode { Fast, Old NNH_DEPRECATED("use Mode::Fast; removed in 2.0") };
NNH_DEPRECATED("use kNewLimit; removed in 2.0") inline constexpr int kOldLimit = 8;
```

A game silences the warnings with the compiler's own flag (`-Wno-deprecated-declarations`); the engine has no switch.
When something may be deprecated and removed: [stability.md](stability.md#deprecation).

## Changing the version

Only at release commits, with the script that rewrites the five lines through the same rules (it refuses `1.0`,
`1.0.0-beta`, …):

```sh
cmake -DVERSION=1.0.0-rc.1 -P scripts/release/set_version.cmake
```

The release process: [spec 034](../../specs/034-versions-and-releases/plan.md#the-release-checklist-fr-24-fr-25-fr-27).
