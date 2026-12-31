# SPDX-License-Identifier: GPL-2.0-or-later
"""What the video tools use of the camera stands in a chapter of their architecture page, for authors of other mods. This compares it with the code.

A hook, DMA channel, interrupt, palette entry, key, file on the card or word of Canon's that is new in the code and has no row there fails with a sentence
that says what to add. The other way round, each name in the column "Name in the code" has to be in the code."""
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
MODULE = ROOT / "src/experimental/video_tools"
PAGE = MODULE / "docs/architecture.md"
CHAPTER = "What the video tools use of the camera"
# Names of the chapter whose code comes with another branch of the same request. One that has arrived has to go from this list; then it is checked too.
NOT_YET: tuple[str, ...] = ()

# The name of a number in the code: which section of the chapter has to have the number, and what it is
WATCHED = (
    (r"INTERRUPT_[A-Z]+", "Hardware units", "an interrupt"),
    (r"(?:[A-Z]+_)?CHANNEL|WRITER|PORT_SELECTOR_READER", "Hardware units", "a DMA channel or unit"),
    (r"WAVEFORM_LAYER|WHO", "Displays", "a layer or the number of its owner"),
    (r"PLACE_[A-Z0-9_]+|[A-Z0-9_]+_ENTRY", "Displays", "an entry of a palette"),
    (r"MEMORY_AREA", "Memory", "a part of Canon's memory"),
    (r"(?:EVENT_)?(?:STICK|DIAL|SET)_[A-Z]+|TOUCH_(?:FIRST|LAST)|KEY_MENU|QUICK_CODE_[A-Z]+", "Buttons and touch", "a key or a touch"),
)
NUMBER = r"(0x[0-9A-Fa-f]+|[0-9]+)[uU]?\b"


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def sources() -> dict[str, str]:
    """The code that runs in the camera, by file name."""
    return {p.name: text(p) for folder in ("src", "inc") for p in sorted((MODULE / folder).iterdir()) if p.suffix in (".c", ".h", ".S", ".inc")}


def without_comments(code: str) -> str:
    return re.sub(r"/\*.*?\*/|//[^\n]*", " ", code, flags=re.S)


def numbers_of(code: str) -> dict[str, int]:
    """Each name that stands for a plain number: of a #define, or in an enum, counted on as the compiler does."""
    code = without_comments(code)
    found = {name: int(value, 0) for name, value in re.findall(r"^#define (\w+) " + NUMBER + r"[ \t]*$", code, re.M)}
    for body in re.findall(r"\benum\b[^{;()]*\{([^}]*)\}", code):
        following: int | None = 0
        for member in body.split(","):
            name, _, value = (part.strip() for part in member.partition("="))
            if value:
                plain = re.fullmatch(NUMBER, value)
                following = int(plain[1], 0) if plain else None
            if name and following is not None:
                found[name] = following
                following += 1
    return found


def sections() -> dict[str, str]:
    """Headline: text, for each part of the chapter."""
    chapter = re.search(r"^## \d+\. " + re.escape(CHAPTER) + r"\n(.*?)(?=^## |\Z)", text(PAGE), re.S | re.M)
    if not chapter:
        raise AssertionError(f"{PAGE.name} has no chapter '{CHAPTER}'")
    parts = re.split(r"^### [\d.]+ (.+)\n", chapter[1], flags=re.M)
    return dict(zip(parts[1::2], parts[2::2]))


def section(begin: str) -> str:
    return next(body for name, body in sections().items() if name.startswith(begin))


def rows(body: str) -> list[list[str]]:
    """The cells of each row of the tables, without the headlines of the columns."""
    cells = [[c.strip() for c in line.strip("|").split("|")] for line in body.splitlines() if line.startswith("|")]
    line = [set("".join(row)) <= set("- ") for row in cells]  # the line below the headlines
    return [row for at, row in enumerate(cells) if not line[at] and not (at + 1 < len(cells) and line[at + 1])]


def said(body: str) -> set[int]:
    """The numbers in the tables of a section; "`1` to `4`" is all four."""
    table = "\n".join("|".join(row) for row in rows(body))
    found = {int(n, 0) for n in re.findall("`" + NUMBER + "`", table)}
    for first, last in re.findall("`" + NUMBER + "` to `" + NUMBER + "`", table):
        found |= set(range(int(first, 0), int(last, 0) + 1))
    return found


def names_in_the_chapter() -> set[str]:
    """The names in the columns that name something in the code."""
    found = set()
    for body in sections().values():
        head = next((line for line in body.splitlines() if line.startswith("|")), "")
        columns = [c.strip() for c in head.strip("|").split("|")]
        for column in ("Name in the code", "Place", "Word"):
            if column in columns:
                for row in rows(body):
                    if len(row) == len(columns):
                        found |= set(re.findall(r"`([A-Za-z_]\w{3,}(?:\.[ch])?)`", row[columns.index(column)]))
    return found


class Resources(unittest.TestCase):
    def missing(self, what: str, name: str, where: str, section_name: str) -> str:
        return (f"{where} has {what} that the chapter '{CHAPTER}' in {PAGE.name} does not name: {name}. Add a row to its section '{section_name}': "
                "which option needs it, when it is held, how it is given back, and what happens when another mod has it")

    def test_each_hook_has_a_row_and_each_row_a_hook(self):
        table = {tuple(re.findall(r"`(0x[0-9A-F]+)`", row[0])) + tuple(re.findall(r"`(\w+)`", row[1])) for row in rows(section("Hooks"))}
        hooks = set()
        for path in sorted((MODULE / "tools").glob("*-hooks.json")):
            for hook in json.loads(text(path))["hooks"]:
                one = (f"0x{hook['va']:X}", hook["destination_symbol"])
                hooks.add(one)
                self.assertIn(one, table, self.missing("a hook", f"{one[1]} at {one[0]}", path.name, "Hooks in Canon's code"))
        self.assertTrue(hooks)
        self.assertEqual(table - hooks, set(), "rows for hooks that no *-hooks.json has: take them out")

    def test_each_channel_interrupt_entry_and_key_has_a_row(self):
        seen = set()
        for file, code in sources().items():
            numbers = numbers_of(code)
            for name, value in numbers.items():
                for pattern, begin, what in WATCHED:
                    if re.fullmatch(pattern, name):
                        seen.add(pattern)
                        self.assertIn(value, said(section(begin)), self.missing(what, f"{name} = 0x{value:X}", file, begin))
            for name in re.findall(r"\bHANDLER\((\w+)\)", without_comments(code)):  # the table of the interrupts that has to be free
                if name in numbers:
                    seen.add("HANDLER")
                    self.assertIn(numbers[name], said(section("Hardware units")), self.missing("an interrupt", f"{name} = 0x{numbers[name]:X}", file, "Hardware units"))
        self.assertIn("HANDLER", seen, "no interrupt was found in the code: does this test still read it?")
        self.assertGreaterEqual(len(seen), 5, "too little was found in the code: does this test still read it?")

    def test_each_file_on_the_card_has_a_row(self):
        table = section("Files on the card")
        files = {name: file for file, code in sources().items() for name in re.findall(r'"([A-Z]:/[^"]+)"', without_comments(code))}
        self.assertTrue(files)
        for name, file in files.items():
            self.assertIn(f"`{name}`", table, self.missing("a file on the card", name, file, "Files on the card"))

    def test_each_word_of_canons_that_is_written_has_a_row(self):
        table = "\n".join(row[0] for row in rows(section("Canon's words that are written")))
        written = {name: file for file, code in sources().items() for name in re.findall(r"\bwrite\(\s*CANON_(\w+)", without_comments(code))}
        self.assertTrue(written)
        for name, file in written.items():
            self.assertIn(f"`{name}`", table, self.missing("a word of Canon's that it writes", name, file, "Canon's words that are written"))

    def test_each_menu_entry_has_a_row(self):
        table = section("Canon's menus")
        for file, code in sources().items():
            for name in re.findall(r"\bCANON_((?:MENU_ENTRY|TEXT_ID)_\w+)", without_comments(code)):
                self.assertIn(f"`{name}`", table, self.missing("an entry of Canon's menu", name, file, "Canon's menus and dialogs"))

    def test_the_names_of_the_chapter_are_in_the_code(self):
        code = "\n".join([*sources(), *sources().values(), text(ROOT / "src/r5_221/canon_names.h"), text(ROOT / "src/r5_221/sound_worker.h"),
                          text(ROOT / "src/experimental/xpan/resident/sound_worker.c")])
        known = set(re.findall(r"\w+\.[ch]\b|\w+", code))
        known |= {name.removeprefix("CANON_") for name in known}
        names = names_in_the_chapter()
        self.assertGreater(len(names), 40)
        self.assertEqual(sorted(names - known - set(NOT_YET)), [], "the chapter has names that are not in the code any more: change or remove their rows")
        self.assertEqual(sorted(known & set(NOT_YET)), [], "these names are in the code now: take them out of NOT_YET in this test")
        self.assertEqual(sorted(set(NOT_YET) - names), [], "NOT_YET has names that the chapter does not use: take them out")


class Reading(unittest.TestCase):
    """The test's own reading of code and tables, so that it cannot go blind without a word."""

    def test_numbers_of_the_code(self):
        code = "#define A_CHANNEL 0x56u /* x */\n#define B (A_CHANNEL + 1u)\nenum { PLACE_A = 0x13B, PLACE_B, PLACE_C = 0x147, PLACE_D = OTHER, PLACE_E };\nenum kind { K0, K1 };"
        self.assertEqual(numbers_of(code), {"A_CHANNEL": 0x56, "PLACE_A": 0x13B, "PLACE_B": 0x13C, "PLACE_C": 0x147, "K0": 0, "K1": 1})

    def test_numbers_of_a_table(self):
        self.assertEqual(said("`9`\n| What | Name |\n| --- | --- |\n| `0x10` to `0x12`, `40` | `7` |\n"), {0x10, 0x11, 0x12, 40, 7})
        self.assertEqual(rows("| What | Name |\n| --- | --- |\n| a | - |\n| b | c |\n"), [["a", "-"], ["b", "c"]])


if __name__ == "__main__":
    unittest.main()
