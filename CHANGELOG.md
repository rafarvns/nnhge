# Changelog

Every change a game developer may notice, per release. The format follows
[Keep a Changelog 1.1.0](https://keepachangelog.com/en/1.1.0/) and the versions
[Semantic Versioning 2.0.0](https://semver.org/) applied to the stable surface of
[docs/api/stability.md](docs/api/stability.md). Each spec's merge adds its lines under "Unreleased"; a release turns
that section into the release's own (process: spec 034).

## [Unreleased]

### Added

- The engine's version in C++ (`<nnh/version.hpp>`: `NNH_VERSION`, `NNH_VERSION_OF`, `nnh::version()`,
  `nnh::version_at_least()`) and CMake (`NNHGE_VERSION_LABEL`, `NNHGE_VERSION_STRING`), and a log line at start naming
  it in Debug and Development builds ([version.md](docs/api/version.md), spec
  [034](specs/034-versions-and-releases/spec.md)).
- `NNH_DEPRECATED("message")` marks an engine function, type, enumerator or variable as deprecated: every use warns with
  what to use instead; deprecated `nnh_add_game()` keywords print a CMake deprecation warning and still work
  ([version.md](docs/api/version.md#deprecating-an-api)).
