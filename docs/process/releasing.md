# Releasing NNHGE

Spec: [034](../../specs/034-versions-and-releases/spec.md) · Decision: [D57](../architecture/decisions.md) ·
What a release promises: [stability.md](../api/stability.md) · Scripts and workflow:
[cmake.md](../tech/cmake.md#the-release-scripts-spec-034)

A release is boring on purpose: a written checklist, the same scripts on every machine, and nothing public without
the maintainer.

## Roles

- **Two steps are public and can't be undone: pushing a release tag and publishing a release.** The maintainer does
  them by hand, or an agent does them only after the maintainer's explicit OK **for that tag, in that session**. The
  checklist marks both lines.
- Pushing a branch, creating the release issue and starting a workflow run are public too: the maintainer's OK each
  time.
- Everything else (the scripts, local snapshots and previews, the build VM, the console runs) needs no OK beyond the
  usual ones (the build VM's rules in [cmake.md](../tech/cmake.md#ci)).
- Before publishing, a wrong draft is fixed by rerunning the workflow, and a wrong **unpublished** tag may be deleted
  and recreated. After publishing, an asset is never replaced or deleted and the tag never moves: a broken release is
  fixed by the next patch (or `-rc.N+1`), whose notes say which release it replaces. With immutable releases on (a
  repository setting, turned on before `v1.0.0-rc.1`), GitHub enforces this, and a published tag's name can never be
  reused.

## Versions

`<nnh/version.hpp>` holds the version ([version.md](../api/version.md)); change it only with
`cmake -DVERSION=X.Y.Z[-rc.N|-dev] -P scripts/release/set_version.cmake`. Between releases `main` says the next
version with `-dev`. For 1.0: `1.0.0-dev` → the candidate commit `1.0.0-rc.1` (tag `v1.0.0-rc.1`) → back to `1.0.0-dev`
→ … → the release commit `1.0.0` (tag `v1.0.0`) → `1.1.0-dev`. Pre-releases are `-rc.N`, N from 1.

## The order

1. Prepare: the release issue `Release vX.Y.Z` from `python -I scripts/docs_tool.py checklist X.Y.Z` (template
   `.github/ISSUE_TEMPLATE/release.md`), the version commit, the changelog section.
2. Check everything before the tag (the first group below), ticking the issue.
3. Push `main` and the annotated tag (maintainer's OK).
4. Run the release workflow on the tag with `dry_run` off (maintainer's OK): a draft release with the assets and notes.
5. Check the draft (the third group).
6. Publish (maintainer's OK). Then `main` back to `-dev`.

A dry run first is cheap: the workflow on `main` (or the candidate commit) with `dry_run` on builds every asset as
workflow artifacts in preview mode and creates nothing. Locally,
`NNH_RELEASE_JOBS=6 sh scripts/release/make_all.sh --ref <commit> --out build/release --preview` does the same on
Windows (Windows `nnh`, 3DS) or the build VM (Linux `nnh`, 3DS).

## Candidates and fixes

- A later candidate (`-rc.2`, …) re-runs the checklist lines its fixes touch, plus the source archive, the prebuilt
  `nnh` and the generated project lines.
- `vX.Y.Z` (final) is tagged on a commit whose changes since the last candidate are only the version, the changelog and
  fixes already checked against a candidate. Its final subset: the examples touched since that candidate, `hello`,
  `platformer/level`, `ui/check`, the generated project, then every line of the third group.
- Fuzz time (spec Q11): every libFuzzer target 5 minutes on the build VM; 30 minutes for the targets whose parser
  changed since the last release. Any crash blocks the release.

## Checklist

Release vX.Y.Z (copy into the issue with `python -I scripts/docs_tool.py checklist X.Y.Z`):

Before the tag:

- [ ] The specs in this release are merged; their docs are true (`python -I scripts/docs_tool.py check`: 0 broken, the
      stability page complete); experimental parts marked
- [ ] `<nnh/version.hpp>` says X.Y.Z (`set_version.cmake X.Y.Z`); `CHANGELOG.md` has `## [X.Y.Z] - <date>` written from
      Unreleased (`docs_tool.py changelog --after-release <previous>`), every deprecation under Deprecated
- [ ] Windows: `pc-debug`, `pc-release`, `3ds-dev`, `3ds-release` build with 0 warnings; `ctest --preset pc-debug` and
      `pc-release` pass
- [ ] `scripts/check_release_strings.sh` on the 3ds-release and pc-release `hello`; `scripts/check_no_3d_symbols.sh` on
      both
- [ ] Build budgets measured (one-file edit: simulator < 2 s, `.3dsx` < 5 s; clean engine) and written in the ROADMAP
- [ ] Build VM: `scripts/vm_check.sh final` (GCC 13 full ctest with `consumer-full`, GCC 14, clang ASan/UBSan, the
      32-bit SSE build, the 3DS builds, `NNH_DEPRECATED` with devkitARM and clang, the release scripts)
- [ ] Every fuzz target 5 minutes (30 for changed parsers), no crash
- [ ] The consumer project and the `nnh new` smoke built **from the source archive** (`make_all.sh --preview`, then
      `nnh new demo` with the preview `nnh` and `NNHGE_ENGINE_DIR` at the unpacked archive) on Windows and Linux
- [ ] `scripts/check_command_length.sh` on the 3DS build folders of the repository and of the consumer project: within
      50 % of the Windows limit
- [ ] Licence and asset audit: every package's linked code and every shipped asset in
      [third-party.md](../tech/third-party.md#what-the-release-packages-contain-spec-034); the `NOTICES` files current
- [ ] Old 3DS XL (Development builds from the release source; the maintainer presses Y): every example's
      `tests/check.nnhs`, the platformer's `level`, `gate` and `doors` scripts, `models/tests/stereo.nnhs`, the
      generated project's `tests/smoke.nnhs`; logs and verdicts from `build/logs/` attached to the issue
- [ ] Old 3DS XL: a `.cia` installed through FBI starts from the HOME Menu; NNH Link pairs with `nnh serve` and builds
      one game; one Release `.3dsx` copied to the SD card opens from the Homebrew Launcher
- [ ] Immutable releases are on in the repository settings (once, before the first release)

The public steps:

- [ ] Push `main` with the release commit **(maintainer's OK)**
- [ ] `git tag -a vX.Y.Z -m "NNHGE X.Y.Z"` and push the tag **(maintainer's OK, for this tag)**
- [ ] Run the Release workflow on `vX.Y.Z` with `dry_run` off **(maintainer's OK)**: a draft release

After the draft:

- [ ] The draft has exactly `nnhge-X.Y.Z-src.tar.gz`, `nnh-X.Y.Z-windows-x64.zip`, `nnh-X.Y.Z-linux-x64.tar.gz`,
      `nnhge-X.Y.Z-3ds.zip`, `nnhge-X.Y.Z-docs.zip`, `SHA256SUMS`; it is a pre-release for `-rc.N`
- [ ] Downloaded: `sha256sum -c SHA256SUMS` passes
- [ ] The prebuilt `nnh` on a clean Windows (Windows Sandbox) and a clean Linux: `nnh --version` says X.Y.Z, release
      build; `nnh doctor` runs; `nnh new demo` writes the archive's URL and SHA-256 (its `SHA256SUMS` line) and
      `nnh run demo --pc --script tests/smoke.nnhs` exits 0
- [ ] The 3DS zip on the Old 3DS XL: one `.3dsx` and NNH Link from the Homebrew Launcher, `audio.cia` from the HOME
      Menu, `NOTICES.txt` present
- [ ] The notes read: the changelog section, the pin lines, the checks, the tool versions, the macOS result, this issue
- [ ] Publish **(maintainer's OK, for this tag)**; then `main` back to the next `-dev`

## After the release

- `main` moves to the next version with `-dev` (`1.1.0-dev` after `1.0.0`; `1.0.0-dev` after a candidate).
- The issue stays as the release's record, linked from its notes.
- Only the latest minor gets patch releases (no long-term branches); a security fix is released the same way.
