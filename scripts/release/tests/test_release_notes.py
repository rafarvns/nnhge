"""Unit tests of the release notes builder (spec 034 T6.10): scripts/release/release_notes.py on fixtures in
scripts/release/tests/data/. Standard library only; ctest release_notes_tests runs:

    python -I scripts/release/tests/test_release_notes.py
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("release_notes", HERE.parent / "release_notes.py")
release_notes = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release_notes)

CHANGELOG = (HERE / "data" / "changelog.txt").read_text(encoding="utf-8")
URL = "https://github.com/rafarvns/nnhge/releases/download/v1.0.0-rc.1/nnhge-1.0.0-rc.1-src.tar.gz"
SHA = "0123456789abcdef" * 4
ISSUE = "https://github.com/rafarvns/nnhge/issues/7"


def make(version="1.0.0-rc.1", mode="release", issue=ISSUE, macos="pass"):
    tools = release_notes.read_tools(HERE / "data")
    return release_notes.notes(version, mode, CHANGELOG, URL, SHA, "rafarvns/nnhge", tools, macos, issue)


class ReleaseNotes(unittest.TestCase):
    def test_the_section_of_the_version_and_only_it(self):
        text = make()
        # The CHANGELOG's relative links point at the files of this tag (a release page has no base for them).
        self.assertIn("### Added\n\n- Everything ([spec 001](https://github.com/rafarvns/nnhge/blob/v1.0.0-rc.1/specs/001-x/"
                      "spec.md)).\n\n### Experimental\n\n- 3D.", text)
        self.assertNotIn("Something new", text)
        self.assertNotIn("Old.", text)

    def test_the_pin_lines_exactly(self):
        self.assertIn(f'```cmake\nset(nnhge_url "{URL}")\nset(nnhge_sha256 "{SHA}")\n```', make())

    def test_a_candidate_says_so_and_a_release_does_not(self):
        self.assertIn("A release candidate of NNHGE 1.0.0", make())
        text = release_notes.notes("0.9.0", "release", CHANGELOG, URL, SHA, "rafarvns/nnhge", {}, "pass", ISSUE)
        self.assertNotIn("release candidate", text)

    def test_how_to_check_the_downloads(self):
        text = make()
        self.assertIn("sha256sum -c SHA256SUMS", text)
        self.assertIn("Get-FileHash .\\nnh-1.0.0-rc.1-windows-x64.zip -Algorithm SHA256", text)
        self.assertIn("gh release verify-asset v1.0.0-rc.1 <file> --repo rafarvns/nnhge", text)
        self.assertIn("devkitPro (the 3DS toolchain) is installed separately", text)

    def test_the_tools_the_macos_result_the_issue_and_the_docs_at_the_tag(self):
        text = make(macos="fail")
        self.assertIn("- Source archive: cmake: cmake version 3.31.6; git: git version 2.47.0; gzip: gzip 1.12\n"
                      "- 3DS package: devkitarm: arm-none-eabi-gcc (devkitARM) 15.1.0; libctru: 2.6.0-1\n"
                      "- macOS: nnh built and its tests run: fail", text)
        self.assertIn(f"- Release checklist: {ISSUE}", text)
        self.assertIn("https://github.com/rafarvns/nnhge/tree/v1.0.0-rc.1/docs", text)

    def test_a_missing_section_is_refused_outside_snapshot_mode(self):
        for mode in ("release", "preview"):
            with self.assertRaisesRegex(ValueError, r"no section \[1\.2\.0\]"):
                make(version="1.2.0", mode=mode)
        self.assertIn("no changelog section", make(version="1.2.0", mode="snapshot", issue=""))

    def test_a_release_needs_its_checklist_issue(self):
        with self.assertRaisesRegex(ValueError, "checklist issue"):
            make(issue="")
        self.assertNotIn("Release checklist", make(mode="preview", issue=""))

    def test_a_bad_sha256_is_refused(self):
        with self.assertRaises(ValueError):
            release_notes.notes("1.0.0-rc.1", "release", CHANGELOG, URL, "ABC", "rafarvns/nnhge", {}, "pass", ISSUE)

    def test_the_same_inputs_give_the_same_text(self):
        self.assertEqual(make(), make())


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"] + sys.argv[1:])
