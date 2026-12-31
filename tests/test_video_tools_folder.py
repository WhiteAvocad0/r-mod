# SPDX-License-Identifier: GPL-2.0-or-later
"""The unit tests of the video tools lie beside their code, in src/experimental/video_tools/tests. An image never has anything of them."""
from pathlib import Path
import re
import shutil
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
for folder in (ROOT / "tools", ROOT / "src" / "experimental" / "video_tools" / "tools", ROOT / "src" / "experimental" / "xpan" / "tools"):
    if str(folder) not in sys.path:
        sys.path.insert(0, str(folder))

import xpan_build  # noqa: E402

MODULE = xpan_build.VIDEO_DIR
TESTS = MODULE / "tests"


def inputs() -> dict[str, bytes]:
    """What an image is made from: the name and content of each file, seen from the folder of the video tools or from the top."""
    found = {}
    for path in xpan_build._tracked_input_paths():
        base = xpan_build.VIDEO_DIR if path.is_relative_to(xpan_build.VIDEO_DIR) else ROOT
        found[path.relative_to(base).as_posix()] = path.read_bytes()
    return found


class TestsFolder(unittest.TestCase):
    def test_no_input_of_an_image_lies_in_it(self):
        self.assertTrue((TESTS / "CMakeLists.txt").is_file())
        self.assertEqual([path for path in xpan_build._tracked_input_paths() if path.resolve().is_relative_to(TESTS)], [])

    def test_an_image_has_the_same_inputs_with_and_without_it(self):
        with_tests = inputs()
        with tempfile.TemporaryDirectory() as tmp:
            copy = Path(tmp).resolve() / MODULE.name
            shutil.copytree(MODULE, copy, ignore=lambda folder, names: ["tests"] if Path(folder) == MODULE else [])
            self.assertFalse((copy / "tests").exists())
            with mock.patch.multiple(xpan_build, VIDEO_DIR=copy, VIDEO_SRC_DIR=copy / "src", VIDEO_INC_DIR=copy / "inc", VIDEO_TOOLS_DIR=copy / "tools"):
                without = inputs()
        self.assertEqual(without, with_tests)

    def test_a_file_of_the_tests_never_stands_in_for_a_source(self):
        """Also with the name of a source: the build looks for a name in the folder of the code itself."""
        for path in TESTS.rglob("*"):
            if path.suffix in (".c", ".h", ".S", ".inc"):
                self.assertFalse(xpan_build._option_source(path.name).resolve().is_relative_to(TESTS), path)

    def test_no_source_includes_anything_of_it(self):
        for path in xpan_build._tracked_input_paths():
            if path.suffix in (".c", ".h", ".S", ".inc"):
                for name in re.findall(r'^\s*#\s*include\s*"([^"]+)"', path.read_text(encoding="utf-8"), re.M):
                    self.assertFalse((path.parent / name).resolve().is_relative_to(TESTS), f"{path}: {name}")


class Index(unittest.TestCase):
    """The table at the beginning of the README names its chapters, and each link leads to one."""

    @staticmethod
    def anchor(headline: str) -> str:
        """As GitHub makes it."""
        return re.sub(r"[^\w\- ]", "", headline.strip().lower()).replace(" ", "-")

    def test_it_names_exactly_the_chapters_in_their_order(self):
        text = (TESTS / "README.md").read_text(encoding="utf-8")
        text = re.sub(r"^```.*?^```$", "", text, flags=re.M | re.S)
        chapters = re.findall(r"^## (.+)$", text, re.M)
        begin, _, _ = text.partition("\n## ")
        self.assertIn("| Chapter | What you find there |\n| --- | --- |\n", begin)
        rows = re.findall(r"^\| \[(.+?)\]\(#(.+?)\) \| (.+) \|$", begin, re.M)
        self.assertEqual([name for name, _, _ in rows], chapters)
        self.assertEqual([link for _, link, _ in rows], [self.anchor(name) for name in chapters])
        self.assertEqual(len(set(chapters)), len(chapters))


class WhatIsTested(unittest.TestCase):
    """The table "What is tested and how" in the README, and the heads of the test files."""

    def setUp(self):
        self.rows = {}
        for line in (TESTS / "README.md").read_text(encoding="utf-8").splitlines():
            match = re.fullmatch(r"\| `([a-z_0-9]+\.(?:c|inc))` \| (.+) \| (.+) \| (.+) \|", line)
            if match:
                name, does, tried, tests = match.groups()
                self.assertNotIn(name, self.rows)
                links = re.findall(r"\[([^\]]+)\]\(([^)]+)\)", tests)
                self.assertTrue(links and all(text == link for text, link in links), line)
                self.rows[name] = [link for _, link in links]
        self.files = {path.name for path in TESTS.glob("test_*.cpp")}

    def test_each_c_file_has_its_row(self):
        self.assertEqual(sorted(self.rows), sorted(path.name for path in (MODULE / "src").iterdir() if path.suffix in (".c", ".inc")))

    def test_each_test_file_stands_in_it_and_is_there(self):
        self.assertEqual({name for names in self.rows.values() for name in names}, self.files)

    def test_a_test_file_names_the_file_that_it_tests(self):
        for name, tests in self.rows.items():
            for test in tests:
                self.assertIn(name, (TESTS / test).read_text(encoding="utf-8"), test)

    def test_the_head_of_each_test_file_says_what_is_real_and_which_limits_it_covers(self):
        for name in self.files:
            head, _, _ = (TESTS / name).read_text(encoding="utf-8").partition("#include")
            for word in ("Real:", "Limits:"):
                self.assertIn(word, head, name)


if __name__ == "__main__":
    unittest.main()
