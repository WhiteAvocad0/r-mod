# SPDX-License-Identifier: GPL-2.0-or-later
"""A long page begins with a table of its chapters. This compares the table with the headlines, and follows the links."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
PAGES = ("docs/usage.md", "src/experimental/video_tools/docs/files.md")
HEAD = "| Chapter | What you find there |"


def headlines(page: str) -> list[tuple[int, str]]:
    """(level, words) of each headline, without the lines of code."""
    return [(len(marks), words) for marks, words in re.findall(r"^(#+) (.+)$", re.sub(r"^```.*?^```", "", page, flags=re.S | re.M), re.M)]


def anchor(words: str) -> str:
    """The end of a link to this headline, as GitHub makes it: of a link in it only the words count."""
    words = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", words)
    return re.sub(r"[^\w\- ]", "", words.lower()).replace(" ", "-")


def index(page: str) -> list[tuple[str, str]]:
    """(words, anchor) of each row of the first table."""
    rows = page.split(HEAD + "\n", 1)[1].split("\n\n", 1)[0].splitlines()[1:]
    return [re.fullmatch(r"\| \[(.+)\]\(#([^)]+)\) \| .+ \|", row).groups() for row in rows]


class Index(unittest.TestCase):
    def test_it_names_exactly_the_chapters(self):
        for name in PAGES:
            page = (ROOT / name).read_text(encoding="utf-8")
            self.assertEqual(index(page), [(words, anchor(words)) for level, words in headlines(page) if level in (2, 3)], name)

    def test_it_stands_before_the_first_chapter(self):
        for name in PAGES:
            page = (ROOT / name).read_text(encoding="utf-8")
            self.assertLess(page.index(HEAD), page.index("\n## "), name)
            self.assertEqual([level for level, _ in headlines(page)].count(1), 1, name)
            self.assertLessEqual(max(level for level, _ in headlines(page)), 4, name)

    def test_each_link_leads_to_a_headline_and_a_file(self):
        for name in PAGES:
            path = ROOT / name
            page = path.read_text(encoding="utf-8")
            for target in re.findall(r"\]\((?!https?:)([^)\s]+)\)", page):
                file, _, at = target.partition("#")
                other = (path.parent / file).resolve() if file else path
                self.assertTrue(other.exists(), f"{name}: {target}")
                if at:
                    self.assertIn(at, [anchor(words) for _, words in headlines(other.read_text(encoding="utf-8"))], f"{name}: {target}")


if __name__ == "__main__":
    unittest.main()
