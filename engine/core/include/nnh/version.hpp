#pragma once
/// @file nnh/version.hpp
/// The engine's version (spec 034, D57; docs/api/version.md): the one place it is written. CMake reads the
/// five `NNH_VERSION_*` lines below before `project()` (cmake/nnh_version_read.cmake), so `NNHGE_VERSION*`,
/// `nnh --version` and the release names all show this number. Edit it only with
/// `cmake -DVERSION=X.Y.Z[-LABEL] -P scripts/release/set_version.cmake`.
///
/// The same on every system; includes nothing; everything is `constexpr` and allocates nothing.
///
/// ```cpp
/// #if NNH_VERSION >= NNH_VERSION_OF(1, 2, 0)
///     use_the_1_2_feature();
/// #endif
/// gfx::draw_text(Screen::Bottom, {4, 228}, nnh::version_string()); // "1.0.0-rc.1"
/// ```

// The version (SemVer 2.0.0). LABEL: "" for a release, "rc.N" for a candidate, "dev" for a build between
// releases.
#define NNH_VERSION_MAJOR 1
#define NNH_VERSION_MINOR 0
#define NNH_VERSION_PATCH 0
#define NNH_VERSION_LABEL "rc.1"
#define NNH_VERSION_STRING "1.0.0-rc.1"

/// One comparable integer for a version: `major * 1000000 + minor * 1000 + patch` (minor and patch stay below
/// 1000).
#define NNH_VERSION_OF(major_, minor_, patch_) ((major_) * 1000000 + (minor_) * 1000 + (patch_))
/// This engine's version as one integer. The label is not part of it: `1.0.0-rc.1` and `1.0.0` compare equal.
#define NNH_VERSION NNH_VERSION_OF(NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH)

/// Marks a function, type, enumerator or variable as deprecated: every use warns with `message`, which names
/// the replacement and the release that removes it. The standard attribute: every supported compiler warns
/// (silence it with the compiler's own flag, `-Wno-deprecated-declarations`). Rules: docs/api/stability.md.
///
/// ```cpp
/// NNH_DEPRECATED("use draw_text(screen, at, text, options); removed in 2.0") void draw_text_old(...);
/// struct NNH_DEPRECATED("use Desc; removed in 2.0") OldDesc { ... };
/// enum class Mode { Fast, Old NNH_DEPRECATED("use Fast; removed in 2.0") };
/// ```
#define NNH_DEPRECATED(message) [[deprecated(message)]]

namespace nnh {

/// The engine's version as a value.
struct Version {
    int major;         ///< 1 in 1.2.3
    int minor;         ///< 2 in 1.2.3
    int patch;         ///< 3 in 1.2.3
    const char* label; ///< "" for a release, "rc.1" for a candidate, "dev" for a build between releases
};

/// `{NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH, NNH_VERSION_LABEL}`.
constexpr Version version() {
    return {NNH_VERSION_MAJOR, NNH_VERSION_MINOR, NNH_VERSION_PATCH, NNH_VERSION_LABEL};
}

/// `NNH_VERSION_STRING`: "1.0.0", "1.0.0-rc.1", "1.1.0-dev".
constexpr const char* version_string() {
    return NNH_VERSION_STRING;
}

/// `NNH_VERSION`: the version as one comparable integer (the label left out).
constexpr int version_number() {
    return NNH_VERSION;
}

/// This engine is `major.minor.patch` or later. The label is ignored: a candidate counts as its release.
constexpr bool version_at_least(int major_wanted, int minor_wanted, int patch_wanted) {
    return NNH_VERSION >= NNH_VERSION_OF(major_wanted, minor_wanted, patch_wanted);
}

} // namespace nnh
