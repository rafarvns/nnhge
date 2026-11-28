"""The stability page check (spec 034 FR-10, AC-3): every public header is classified on docs/api/stability.md.

Called by `docs_tool.py check` (standard library only, loaded by path so it works under `python -I`). The page's table
rows start with the header in the form `<nnh/name.hpp>`, then its class, then a link to its API page:

    | `<nnh/mesh.hpp>` | experimental | [mesh](mesh.md) | ... |

Folder rows (`<nnh/detail/*.hpp>`) classify a whole folder. The check fails on a public header missing from the page,
a row naming a header or folder that doesn't exist, a header in two rows, an unknown class, and an experimental (or
partly experimental) header or API page without the marker text. Tested by scripts/tests/test_docs_tool.py.
"""

from __future__ import annotations

import re
from pathlib import Path

CLASSES = ("stable", "stable with experimental parts", "experimental", "not stable")
MARKER = "Experimental in 1.x"
ROW_RE = re.compile(r"^\|\s*`?<(nnh/[^>]+)>`?\s*\|\s*([^|]*?)\s*\|(.*)$")
LINK_RE = re.compile(r"\]\(([^)#\s]+)")
PAGE_TOP_LINES = 12  # an experimental page carries the marker this near its top


def public_headers(root: Path) -> dict[str, Path]:
    """`nnh/name.hpp` -> file, for the game-facing headers and the systems' extension headers."""
    found: dict[str, Path] = {}
    for path in sorted((root / "engine/core/include/nnh").glob("*.hpp")):
        found[f"nnh/{path.name}"] = path
    for include in sorted((root / "engine/platforms").glob("*/include")):
        for path in sorted(include.rglob("*.hpp")):
            found[path.relative_to(include).as_posix()] = path
    return found


def header_folders(root: Path) -> set[str]:
    """`nnh/<folder>` for every folder of headers below an include root (detail, platform, 3ds, ...)."""
    roots = [root / "engine/core/include", root / "engine/core/contract"]
    roots += sorted((root / "engine/platforms").glob("*/include"))
    return {p.relative_to(r).as_posix() for r in roots if r.is_dir() for p in r.rglob("*") if p.is_dir()}


def page_rows(text: str) -> list[tuple[int, str, str, str]]:
    """(line, name, class, rest of the row) for each table row that starts with a header."""
    rows = []
    for number, line in enumerate(text.splitlines(), 1):
        m = ROW_RE.match(line.strip())
        if m:
            rows.append((number, m.group(1), m.group(2).strip().lower(), m.group(3)))
    return rows


def check(root: Path, page: Path) -> list[str]:
    """Problems with `page` against the headers below `root` (empty: the page is right)."""
    return check_text(root, page.read_text(encoding="utf-8"), page.name, page.parent)


def check_text(root: Path, text: str, where: str, page_dir: Path) -> list[str]:
    """check() on a page's text; `where` names it in the messages, `page_dir` resolves its links."""
    headers = public_headers(root)
    folders = header_folders(root)
    errors: list[str] = []
    seen: dict[str, int] = {}
    for number, name, klass, rest in page_rows(text):
        at = f"{where}:{number}"
        if klass not in CLASSES:
            errors.append(f"{at}: <{name}>: unknown class \"{klass}\" (one of: {', '.join(CLASSES)})")
        if name in seen:
            errors.append(f"{at}: <{name}> is classified twice (first at line {seen[name]})")
            continue
        seen[name] = number
        if name.endswith("/*.hpp"):
            if name[: -len("/*.hpp")] not in folders:
                errors.append(f"{at}: <{name}>: no such header folder")
            continue
        if name not in headers:
            errors.append(f"{at}: <{name}>: no such public header")
            continue
        if "experimental" in klass:
            errors += marker_errors(at, name, klass, headers[name], page_dir, rest)
    classified_folders = {n[: -len("/*.hpp")] for n in seen if n.endswith("/*.hpp")}
    for name in headers:
        if name not in seen and not any(name.startswith(f + "/") for f in classified_folders):
            errors.append(f"{where}: <{name}> is not classified (add a row: stable, experimental or not stable)")
    return errors


def marker_errors(at: str, name: str, klass: str, header: Path, page_dir: Path, rest: str) -> list[str]:
    """An experimental header and its API page say so (FR-9): the header's text, the page's top (or, for a partly
    experimental header, anywhere in the page)."""
    errors = []
    if MARKER not in header.read_text(encoding="utf-8"):
        errors.append(f"{at}: <{name}> is {klass} but its header lacks \"{MARKER}\"")
    links = LINK_RE.findall(rest)
    if not links:
        errors.append(f"{at}: <{name}>: no link to its API page in the row")
        return errors
    api = (page_dir / links[0]).resolve()
    if not api.is_file():
        errors.append(f"{at}: <{name}>: API page {links[0]} not found")
        return errors
    lines = api.read_text(encoding="utf-8").splitlines()
    scope = lines if klass == "stable with experimental parts" else lines[:PAGE_TOP_LINES]
    if not any(MARKER in line for line in scope):
        place = "" if klass == "stable with experimental parts" else f" in its first {PAGE_TOP_LINES} lines"
        errors.append(f"{at}: <{name}>: API page {links[0]} lacks \"{MARKER}\"{place}")
    return errors
