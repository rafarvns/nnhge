"""Unit tests of the docs tool's checks (spec 034): the stability page (FR-10, AC-3), the changelog draft (FR-14, AC-5)
and the checklist (FR-24). Standard library only; fixtures are .txt files in scripts/tests/data/ (not .md, so the
links check doesn't read them). ctest docs_tool_tests runs:

    python -I scripts/tests/test_docs_tool.py
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
DATA = HERE / "data"


def load(name: str):
    spec = importlib.util.spec_from_file_location(name, ROOT / "scripts" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


stability = load("docs_stability")
FIXTURE = DATA / "stability"
PAGE_OK = (FIXTURE / "page_ok.txt").read_text(encoding="utf-8")


def problems(text: str) -> list[str]:
    return stability.check_text(FIXTURE / "tree", text, "page.txt", FIXTURE)


class StabilityCheck(unittest.TestCase):
    def test_a_page_classifying_every_header_once_passes(self):
        self.assertEqual(problems(PAGE_OK), [])

    def test_a_header_missing_from_the_page_fails(self):
        text = PAGE_OK.replace("| `<nnh/plain.hpp>` | stable | [plain](plain.txt) |\n", "")
        self.assertEqual(problems(text), ["page.txt: <nnh/plain.hpp> is not classified "
                                          "(add a row: stable, experimental or not stable)"])

    def test_an_extension_header_missing_from_the_page_fails(self):
        text = PAGE_OK.replace("| `<nnh/3ds/console.hpp>` | stable | |\n", "")
        self.assertIn("<nnh/3ds/console.hpp> is not classified", "\n".join(problems(text)))

    def test_a_row_naming_a_header_that_does_not_exist_fails(self):
        text = PAGE_OK + "| `<nnh/gone.hpp>` | stable | |\n"
        self.assertEqual(problems(text), ["page.txt:12: <nnh/gone.hpp>: no such public header"])

    def test_a_folder_row_naming_no_folder_fails(self):
        text = PAGE_OK + "| `<nnh/nowhere/*.hpp>` | not stable | |\n"
        self.assertEqual(problems(text), ["page.txt:12: <nnh/nowhere/*.hpp>: no such header folder"])

    def test_a_header_in_two_rows_fails(self):
        text = PAGE_OK + "| `<nnh/plain.hpp>` | experimental | |\n"
        self.assertEqual(problems(text), ["page.txt:12: <nnh/plain.hpp> is classified twice (first at line 5)"])

    def test_an_unknown_class_fails(self):
        text = PAGE_OK.replace("| `<nnh/plain.hpp>` | stable |", "| `<nnh/plain.hpp>` | mostly stable |")
        self.assertEqual(len(problems(text)), 1)
        self.assertIn("page.txt:5: <nnh/plain.hpp>: unknown class \"mostly stable\"", problems(text)[0])

    def test_an_experimental_header_without_the_marker_fails(self):
        text = PAGE_OK.replace("| `<nnh/quiet.hpp>` | stable |", "| `<nnh/quiet.hpp>` | experimental |")
        self.assertEqual(problems(text), [
            "page.txt:8: <nnh/quiet.hpp> is experimental but its header lacks \"Experimental in 1.x\"",
            "page.txt:8: <nnh/quiet.hpp>: API page api/quiet.txt lacks \"Experimental in 1.x\" in its first 12 lines"])

    def test_an_experimental_page_with_the_marker_only_far_down_fails(self):
        text = PAGE_OK.replace("[shiny](api/shiny.txt)", "[shiny](api/mixed.txt)")
        self.assertEqual(problems(text), ["page.txt:7: <nnh/shiny.hpp>: API page api/mixed.txt lacks "
                                          "\"Experimental in 1.x\" in its first 12 lines"])

    def test_a_partly_experimental_page_without_the_marker_fails(self):
        text = PAGE_OK.replace("[mixed](api/mixed.txt)", "[mixed](api/quiet.txt)")
        self.assertEqual(problems(text), ["page.txt:6: <nnh/mixed.hpp>: API page api/quiet.txt lacks "
                                          "\"Experimental in 1.x\""])

    def test_an_experimental_row_without_its_page_fails(self):
        text = PAGE_OK.replace("[shiny](api/shiny.txt)", "")
        self.assertEqual(problems(text), ["page.txt:7: <nnh/shiny.hpp>: no link to its API page in the row"])

    def test_the_real_page_classifies_every_real_header(self):
        self.assertEqual(stability.check(ROOT, ROOT / "docs/api/stability.md"), [])


changelog = load("docs_changelog")
CL = DATA / "changelog"


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


class ChangelogDraft(unittest.TestCase):
    def draft(self, after=None):
        return changelog.draft(text(CL / "specs_index.txt"), text(CL / "roadmap.txt"), after)

    def test_every_implemented_spec_in_number_order_with_its_roadmap_lines(self):
        self.assertEqual(self.draft(), text(CL / "expected_all.txt"))

    def test_after_a_spec_starts_with_the_next_one(self):
        self.assertEqual(self.draft(2), text(CL / "expected_after_002.txt"))

    def test_the_draft_is_the_same_twice(self):
        self.assertEqual(self.draft(1), self.draft(1))

    def test_an_unknown_spec_number_is_refused(self):
        with self.assertRaisesRegex(ValueError, "no spec 099 in the specs index"):
            self.draft(99)

    def test_after_a_release_starts_after_the_highest_spec_its_section_links(self):
        self.assertEqual(changelog.highest_spec(text(CL / "changelog.txt"), "0.2.0"), 2)
        self.assertEqual(changelog.highest_spec(text(CL / "changelog.txt"), "0.1.0"), 1)

    def test_a_release_without_a_section_is_refused(self):
        with self.assertRaisesRegex(ValueError, r"no section \[0\.3\.0\]"):
            changelog.highest_spec(text(CL / "changelog.txt"), "0.3.0")

    def test_the_command_writes_no_file(self):
        before = {p: p.stat().st_mtime_ns for p in ROOT.glob("*.md")}
        changelog.draft(text(ROOT / "specs/README.md"), text(ROOT / "docs/ROADMAP.md"), None)
        self.assertEqual(before, {p: p.stat().st_mtime_ns for p in ROOT.glob("*.md")})


class Checklist(unittest.TestCase):
    def test_the_checklist_section_with_the_version_filled_in(self):
        page = text(DATA / "checklist" / "releasing.txt")
        self.assertEqual(changelog.checklist(page, "1.0.0-rc.1"), text(DATA / "checklist" / "expected.txt"))

    def test_a_version_that_is_not_a_release_is_refused(self):
        page = text(DATA / "checklist" / "releasing.txt")
        for bad in ("1.0", "1.0.0-beta", "1.1.0-dev", "v1.0.0", "1.0.0-rc.1000"):
            with self.assertRaises(ValueError):
                changelog.checklist(page, bad)

    def test_a_page_without_a_checklist_is_refused(self):
        with self.assertRaisesRegex(ValueError, "no '## Checklist' section"):
            changelog.checklist("# Releasing\n\nNothing.\n", "1.0.0")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"] + sys.argv[1:])
