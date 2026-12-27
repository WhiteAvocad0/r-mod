# SPDX-License-Identifier: GPL-2.0-or-later
"""A long page begins with a table of its chapters. This compares the table with the headlines, and follows the links."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
VIDEO_TOOLS = "src/experimental/video_tools/"
PAGES = ("docs/usage.md", VIDEO_TOOLS + "README.md", VIDEO_TOOLS + "docs/architecture.md", VIDEO_TOOLS + "docs/files.md",
         VIDEO_TOOLS + "docs/porting-to-another-camera.md", VIDEO_TOOLS + "docs/tested.md", VIDEO_TOOLS + "docs/pictures/README.md",
         *(VIDEO_TOOLS + f"docs/user-guide{language}.md" for language in ("", ".zh_CN", ".es", ".de", ".fr")))
HEAD = "| Chapter | What you find there |"
HEADS = {".zh_CN.md": "| 章节 | 内容 |", ".es.md": "| Capítulo | Contenido |", ".de.md": "| Kapitel | Inhalt |",
         ".fr.md": "| Chapitre | Contenu |"}  # of a page in another language


def headlines(page: str) -> list[tuple[int, str]]:
    """(level, words) of each headline, without the lines of code."""
    return [(len(marks), words) for marks, words in re.findall(r"^(#+) (.+)$", re.sub(r"^```.*?^```", "", page, flags=re.S | re.M), re.M)]


def anchor(words: str) -> str:
    """The end of a link to this headline, as GitHub makes it: of a link in it only the words count."""
    words = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", words)
    return re.sub(r"[^\w\- ]", "", words.lower()).replace(" ", "-")


def head(name: str) -> str:
    return next((words for end, words in HEADS.items() if name.endswith(end)), HEAD)


def index(page: str, first: str = HEAD) -> list[tuple[str, str]]:
    """(words, anchor) of each row of the table that begins with this line."""
    rows = page.split(first + "\n", 1)[1].split("\n\n", 1)[0].splitlines()[1:]
    return [re.fullmatch(r"\| \[(.+)\]\(#([^)]+)\) \| .+ \|", row).groups() for row in rows]


class Index(unittest.TestCase):
    def test_it_names_exactly_the_chapters(self):
        for name in PAGES:
            page = (ROOT / name).read_text(encoding="utf-8")
            self.assertEqual(index(page, head(name)), [(words, anchor(words)) for level, words in headlines(page) if level in (2, 3)], name)

    def test_it_stands_before_the_first_chapter(self):
        for name in PAGES:
            page = (ROOT / name).read_text(encoding="utf-8")
            self.assertLess(page.index(head(name)), page.index("\n## "), name)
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
