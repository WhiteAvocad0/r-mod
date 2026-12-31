# SPDX-License-Identifier: GPL-2.0-or-later
"""The two files on the card that keep the choice of an image with --scopes: their names and numbers are the same in the sources, the builder and the guide.

What the entries in Canon's menu and the file do is tested in src/experimental/video_tools/tests, and the machine code of the hooks is compared
in the builder (LinkedImage in test_scopes.py).
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_scopes import ROOT, VIDEO_SRC, vm  # noqa: E402

import scopes as sco  # noqa: E402


class FileNames(unittest.TestCase):
    def test_the_numbers_of_the_diagrams_in_the_file_stay(self):
        text = (VIDEO_SRC / "scopes.h").read_text()
        for number, name in enumerate(sco.DIAGRAMS, 1):
            self.assertRegex(text, rf"SCOPES_{name.upper()} {number}u?\b")

    def test_the_paths_are_those_of_the_builder_and_of_the_guide(self):
        for path in vm.FILE_PATHS:
            with self.subTest(path=path):
                self.assertIn(f'"{path[:-1].decode()}"', (VIDEO_SRC / "video_menu.h").read_text())
                self.assertIn(f"`{path[3:-1].decode()}`", (ROOT / "docs" / "usage.md").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
