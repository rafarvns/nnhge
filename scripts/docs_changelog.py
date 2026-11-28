"""The changelog draft and the release checklist (spec 034 FR-14, FR-24), for `docs_tool.py changelog|checklist`.

Pure functions of the files' text (standard library only, loaded by path so it works under `python -I`); they never
write a file: the maintainer edits the draft into CHANGELOG.md, and pastes the checklist into the release issue.
Tested by scripts/tests/test_docs_tool.py on fixtures in scripts/tests/data/.
"""

from __future__ import annotations

import re
from pathlib import Path

SPEC_ROW_RE = re.compile(r"^\|\s*(\d{3})\s*\|(.*)\|([^|]*)\|\s*$")
TITLE_RE = re.compile(r"\[([^\]]+)\]\(([^)\s]+)\)")
IMPLEMENTED_RE = re.compile(r"(?<!not )\bimplemented\b")
TICKED_RE = re.compile(r"^- \[x\] (.*)$")
LINK_TARGET_RE = re.compile(r"(\]\()([^)\s]+)(\))")
RELEASE_RE = re.compile(r"^\d+\.\d+\.\d+(-rc\.[1-9]\d{0,2})?$")


def implemented_specs(specs_index: str) -> dict[int, tuple[str, str]]:
    """Spec number -> (title, link from the repository root) for every row whose status says implemented."""
    found: dict[int, tuple[str, str]] = {}
    for line in specs_index.splitlines():
        row = SPEC_ROW_RE.match(line)
        if not row:
            continue
        title = TITLE_RE.search(row.group(2))
        if title and IMPLEMENTED_RE.search(row.group(3)):
            found[int(row.group(1))] = (title.group(1), "specs/" + title.group(2))
    return found


def spec_numbers(specs_index: str) -> set[int]:
    return {int(m.group(1)) for m in map(SPEC_ROW_RE.match, specs_index.splitlines()) if m}


def from_docs(line: str) -> str:
    """A ROADMAP line's relative links, rewritten for a file at the repository root (CHANGELOG.md)."""
    def rewrite(m: re.Match) -> str:
        target = m.group(2)
        if target.startswith(("http://", "https://", "mailto:", "#")):
            return m.group(0)
        target = target[3:] if target.startswith("../") else "docs/" + target
        return m.group(1) + target + m.group(3)
    return LINK_TARGET_RE.sub(rewrite, line)


def roadmap_notes(roadmap: str, number: int) -> list[str]:
    """The ticked ROADMAP lines that link to spec `number`, in file order."""
    marker = f"specs/{number:03d}-"
    notes = []
    for line in roadmap.splitlines():
        ticked = TICKED_RE.match(line)
        if ticked and marker in line:
            notes.append(from_docs(ticked.group(1)))
    return notes


def draft(specs_index: str, roadmap: str, after: int | None) -> str:
    """`### Added` lines for every implemented spec numbered above `after` (all with None), in number order, each
    with its ROADMAP lines as notes. ValueError when `after` names no spec of the index."""
    if after is not None and after not in spec_numbers(specs_index):
        raise ValueError(f"no spec {after:03d} in the specs index")
    lines = ["### Added", ""]
    for number, (title, link) in sorted(implemented_specs(specs_index).items()):
        if after is not None and number <= after:
            continue
        lines.append(f"- {title} ([spec {number:03d}]({link}))")
        lines += [f"  - {note}" for note in roadmap_notes(roadmap, number)]
    return "\n".join(lines) + "\n"


def release_section(changelog: str, version: str) -> str:
    """The text of CHANGELOG.md's `## [version]` section. ValueError when there is none."""
    start = re.search(rf"^## \[{re.escape(version)}\].*$", changelog, re.MULTILINE)
    if not start:
        raise ValueError(f"CHANGELOG.md has no section [{version}]")
    end = re.search(r"^## ", changelog[start.end():], re.MULTILINE)
    return changelog[start.end(): start.end() + end.start()] if end else changelog[start.end():]


def highest_spec(changelog: str, version: str) -> int:
    """The highest spec number CHANGELOG.md's section for `version` links (0 when it links none)."""
    numbers = [int(n) for n in re.findall(r"specs/(\d{3})-", release_section(changelog, version))]
    return max(numbers, default=0)


def checklist(releasing: str, version: str) -> str:
    """releasing.md's `## Checklist` section (without its heading) with `X.Y.Z` replaced by `version` (a release or a
    candidate: `1.0.0`, `1.0.0-rc.1`). ValueError for another version or a page without the section."""
    if not RELEASE_RE.match(version):
        raise ValueError(f"{version!r} is not a release version (X.Y.Z or X.Y.Z-rc.N)")
    start = re.search(r"^## Checklist\s*$", releasing, re.MULTILINE)
    if not start:
        raise ValueError("releasing.md has no '## Checklist' section")
    rest = releasing[start.end():]
    end = re.search(r"^## ", rest, re.MULTILINE)
    body = (rest[: end.start()] if end else rest).strip("\n")
    return body.replace("X.Y.Z", version) + "\n"


def cmd_changelog(root: Path, args: list[str]) -> int:
    """`docs_tool.py changelog [--after NNN | --after-release X.Y.Z]`: the draft, printed, never written."""
    read = lambda rel: (root / rel).read_text(encoding="utf-8")  # noqa: E731
    try:
        after = None
        if args[:1] == ["--after"] and len(args) == 2 and args[1].isdigit():
            after = int(args[1])
        elif args[:1] == ["--after-release"] and len(args) == 2:
            after = highest_spec(read("CHANGELOG.md"), args[1])
        elif args:
            print("usage: docs_tool.py changelog [--after NNN | --after-release X.Y.Z]")
            return 2
        print(draft(read("specs/README.md"), read("docs/ROADMAP.md"), after or None), end="")
    except ValueError as error:
        print(f"docs_tool.py changelog: {error}")
        return 1
    return 0


def cmd_checklist(root: Path, version: str) -> int:
    """`docs_tool.py checklist X.Y.Z`: releasing.md's checklist with the version filled in, for the release issue."""
    try:
        print(checklist((root / "docs/process/releasing.md").read_text(encoding="utf-8"), version), end="")
    except (ValueError, OSError) as error:
        print(f"docs_tool.py checklist: {error}")
        return 1
    return 0
