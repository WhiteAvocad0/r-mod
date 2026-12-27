# SPDX-License-Identifier: GPL-2.0-or-later
"""Each picture and each diagram of a page has a caption with its number right below it, and a footnote that says under which licence it may be used."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
DOCS = "src/experimental/video_tools/docs/"
# Each page, and how it calls a figure in its language. A caption: **Figure 1.** What it shows.[^name]
PAGES = {
    DOCS + "architecture.md": "Figure",
    DOCS + "user-guide.md": "Figure", DOCS + "user-guide.zh_CN.md": "图", DOCS + "user-guide.es.md": "Figura",
    DOCS + "user-guide.de.md": "Abbildung", DOCS + "user-guide.fr.md": "Figure",
}
FIGURE = re.compile(r"^(?:```mermaid\n.*?^```|!\[[^\n]*|<img [^\n]*)$", re.S | re.M)
LICENCE = re.compile(r"GPL-2\.0-or-later|CC0")


def faults(page: str, word: str) -> list[str]:
    """What is wrong with the captions and footnotes of a page."""
    found, used = [], set()
    caption = re.compile(rf"\n\n?\*\*{word} (\d+)\.\*\* \S[^\n]*?((?:\[\^[\w-]+\])+)(?=\n\n|\n*\Z)")
    figures = list(FIGURE.finditer(page))
    if not figures:
        found.append("no picture and no diagram")
    for number, figure in enumerate(figures, 1):
        below = caption.match(page, figure.end())
        if not below:
            found.append(f"no caption right below number {number}")
        elif int(below[1]) != number:
            found.append(f"number {below[1]} in place of {number}")
        if below:
            used |= set(re.findall(r"\[\^([\w-]+)\]", below[2]))
    if len(re.findall(rf"^\*\*{word} \d+\.\*\*", page, re.M)) != len(figures):
        found.append("not as many captions as pictures and diagrams")
    notes = dict(re.findall(r"^\[\^([\w-]+)\]: (.+)$", page, re.M))
    for name in sorted(used):
        if not LICENCE.search(notes.get(name, "")):
            found.append(f"no footnote with a licence: {name}")
    for number in re.findall(rf"\b{word} (\d+)", page):
        if not 1 <= int(number) <= len(figures):
            found.append(f"the text names number {number}, which does not exist")
    return found


class Figures(unittest.TestCase):
    def test_each_has_its_caption_and_its_licence(self):
        for name, word in PAGES.items():
            with self.subTest(name):
                self.assertEqual(faults((ROOT / name).read_text(encoding="utf-8"), word), [])

    def test_what_counts_as_a_fault(self):
        note = "\n[^a]: Diagrams: GPL-2.0-or-later.\n"
        one, two = "```mermaid\nx\n```\n**Figure 1.** A.[^a]\n", "\n![b](b.jpg)\n\n**Figure 2.** B.[^a]\n"
        self.assertEqual(faults(one + two + note, "Figure"), [])
        for bad in (one + two, one + two.replace("2", "3") + note, one + two.replace("**Figure 2.** B.[^a]", "Words") + note, one + two.replace("[^a]", "") + note,
                    one + two.replace("\n\n**", "\n\nWords\n\n**") + note, one + two + "\nSee Figure 3.\n" + note, one + two + "\n**Figure 3.** C.[^a]\n" + note,
                    one + two + "\n[^a]: Diagrams.\n", "Words\n"):
            self.assertNotEqual(faults(bad, "Figure"), [], bad)


if __name__ == "__main__":
    unittest.main()
