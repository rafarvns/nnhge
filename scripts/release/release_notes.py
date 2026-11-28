#!/usr/bin/env python3
"""The release notes notes.md (spec 034 FR-13, FR-21, FR-23): the CHANGELOG section of the version, the two pin lines
to paste into a game project, how to check SHA256SUMS and the attestation, "devkitPro is installed separately", the
tool versions, the macOS result, the checklist issue and the docs at the tag. Standard library only; writes only the
file named by --out (or prints). Tested by scripts/release/tests/test_release_notes.py.

  python -I scripts/release/release_notes.py --version 1.0.0-rc.1 --mode release --changelog CHANGELOG.md \\
      --url <archive URL> --sha256 <hex> [--repo rafarvns/nnhge] [--tools <dir>] [--macos pass|fail|not run] \\
      [--issue <URL>] [--out notes.md]
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

PART_TITLES = {"source": "Source archive", "nnh-linux": "nnh (Linux)", "nnh-windows": "nnh (Windows)",
               "nnh-macos": "nnh (macOS, not shipped)", "3ds": "3DS package"}


def changelog_section(changelog: str, version: str) -> str | None:
    """The body of `## [version] ...` (without its heading), or None."""
    start = re.search(rf"^## \[{re.escape(version)}\][^\n]*\n", changelog, re.MULTILINE)
    if not start:
        return None
    end = re.search(r"^## ", changelog[start.end():], re.MULTILINE)
    body = changelog[start.end(): start.end() + end.start()] if end else changelog[start.end():]
    return body.strip("\n")


def absolute_links(text: str, repo: str, tag: str) -> str:
    """CHANGELOG.md's links are relative to the repository root; a release page has no base, so they point at the
    files of this tag."""
    def rewrite(m: re.Match) -> str:
        target = m.group(2)
        if target.startswith(("http://", "https://", "mailto:", "#")):
            return m.group(0)
        return f"{m.group(1)}https://github.com/{repo}/blob/{tag}/{target}{m.group(3)}"
    return re.sub(r"(\]\()([^)\s]+)(\))", rewrite, text)


def tool_lines(tools: dict[str, str]) -> list[str]:
    """`- Part: name version; ...` per tools-<part>.txt, in a fixed order."""
    lines = []
    for part in sorted(tools, key=lambda p: (list(PART_TITLES).index(p) if p in PART_TITLES else 99, p)):
        entries = [line.strip() for line in tools[part].splitlines() if line.strip()]
        lines.append(f"- {PART_TITLES.get(part, part)}: " + "; ".join(entries))
    return lines


def notes(version: str, mode: str, changelog: str, url: str, sha256: str, repo: str, tools: dict[str, str],
          macos: str, issue: str, name: str = "") -> str:
    """notes.md's text (`name`: the assets' names' part, the version but in snapshot mode). ValueError: no CHANGELOG
    section outside snapshot mode; no checklist issue in release mode."""
    name = name or version
    if not re.fullmatch(r"[0-9a-f]{64}", sha256):
        raise ValueError(f"--sha256 {sha256!r} is not 64 lowercase hex digits")
    section = changelog_section(changelog, version)
    if section is None and mode != "snapshot":
        raise ValueError(f"CHANGELOG.md has no section [{version}] (write it before the release)")
    if not issue and mode == "release":
        raise ValueError("a release needs its checklist issue (--issue, titled \"Release v" + version + "\")")
    tag = f"v{version}"
    out = [f"# NNHGE {version}", ""]
    if "-rc." in version:
        out += [f"A release candidate of NNHGE {version.split('-')[0]}: try it, report what breaks; it is outside the "
                "1.x promise until the final release.", ""]
    body = absolute_links(section, repo, tag) if section is not None else "(a snapshot of the tooling: no changelog section)"
    out += [body, ""]
    out += ["## Use it in a game project", "",
            "`nnh new` of this release writes these lines; to upgrade a project, paste them into its `CMakeLists.txt`:",
            "", "```cmake", f'set(nnhge_url "{url}")', f'set(nnhge_sha256 "{sha256}")', "```", ""]
    out += ["## Check the downloads", "",
            "Every asset's SHA-256 is in `SHA256SUMS`.", "",
            "- Linux: `sha256sum -c SHA256SUMS --ignore-missing`",
            f"- Windows (PowerShell): `Get-FileHash .\\nnh-{name}-windows-x64.zip -Algorithm SHA256` and compare",
            f"- GitHub's signed attestation of an asset: `gh release verify-asset {tag} <file> --repo {repo}`", "",
            "`nnh.exe` is not signed: Windows may warn the first time it runs.", "",
            "devkitPro (the 3DS toolchain) is installed separately: https://devkitpro.org. It is not part of this "
            "release.", ""]
    out += ["## Built with", ""] + tool_lines(tools) + [f"- macOS: nnh built and its tests run: {macos}", ""]
    out += ["## Links", "", f"- Documentation at this release: https://github.com/{repo}/tree/{tag}/docs",
            f"- Changes: https://github.com/{repo}/blob/{tag}/CHANGELOG.md"]
    if issue:
        out.append(f"- Release checklist: {issue}")
    return "\n".join(out) + "\n"


def read_tools(folder: Path | None) -> dict[str, str]:
    if folder is None:
        return {}
    return {p.stem[len("tools-"):]: p.read_text(encoding="utf-8") for p in sorted(folder.glob("tools-*.txt"))}


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Writes the release notes (spec 034).")
    parser.add_argument("--version", required=True)
    parser.add_argument("--name", default="")
    parser.add_argument("--mode", choices=["release", "preview", "snapshot"], required=True)
    parser.add_argument("--changelog", required=True, type=Path)
    parser.add_argument("--url", required=True)
    parser.add_argument("--sha256", required=True)
    parser.add_argument("--repo", default="rafarvns/nnhge")
    parser.add_argument("--tools", type=Path)
    parser.add_argument("--macos", default="not run")
    parser.add_argument("--issue", default="")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args(argv[1:])
    try:
        text = notes(args.version, args.mode, args.changelog.read_text(encoding="utf-8"), args.url, args.sha256,
                     args.repo, read_tools(args.tools), args.macos, args.issue, args.name)
    except ValueError as error:
        print(f"release_notes: {error}", file=sys.stderr)
        return 1
    if args.out:
        args.out.write_text(text, encoding="utf-8", newline="\n")
    else:
        sys.stdout.reconfigure(encoding="utf-8")
        print(text, end="")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
