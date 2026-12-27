# SPDX-License-Identifier: GPL-2.0-or-later
"""The guide to the video tools (src/experimental/video_tools/docs), its pictures and its languages.

The pictures are made again and compared with the files, so a menu row, a button or a limit cannot change without them. No ROM, no camera and no
network is needed. When a test here fails after a change of the video tools: run "python3 src/experimental/video_tools/docs/pictures", look at the
pictures, write what is new into the English guide, then into the others.
"""
import ctypes as C
import hashlib
import re
import struct
import sys
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
MODULE = ROOT / "src" / "experimental" / "video_tools"
GUIDE_DIR = MODULE / "docs"
for _path in (GUIDE_DIR / "pictures", ROOT / "src" / "experimental" / "xpan" / "tools"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import camera as cam  # noqa: E402
import canvas  # noqa: E402
import pictures  # noqa: E402
import scenes  # noqa: E402

GUIDE = GUIDE_DIR / "user-guide.md"
OTHERS = {language: GUIDE_DIR / f"user-guide.{language}.md" for language in ("zh_CN", "es", "de", "fr")}
IMAGES = GUIDE_DIR / "images"
TEXT = GUIDE.read_text(encoding="utf-8")
REPAIR = "run: python3 src/experimental/video_tools/docs/pictures"


def plain(text):
    """Without blocks of code, whose lines may begin with #."""
    return re.sub(r"```.*?```", "", text, flags=re.S)


def headings(text):
    """[(level, words)]"""
    return [(len(marks), words) for marks, words in re.findall(r"^(#+) (.+)$", plain(text), re.M)]


def chapters(text):
    """What stands before the first chapter, then each chapter with its headline. The notes for this test are left out."""
    return re.split(r"^(?=## )", re.sub(r"<!-- en: \w+ -->\n+", "", text), flags=re.M)


def checksum(chapter):
    return hashlib.sha256(chapter.strip().encode()).hexdigest()[:8]


class Pages(unittest.TestCase):
    """The tables at the beginning of each page, and the links, are checked in test_docs_index.py."""

    def test_numbers_of_chapters_have_no_gap(self):
        chapter = part = 0
        for level, words in headings(TEXT)[1:]:
            if level == 2:
                chapter, part = chapter + 1, 0
                self.assertTrue(words.startswith(f"{chapter}. "), words)
            else:
                part += 1
                self.assertTrue(level == 3 and words.startswith(f"{chapter}.{part} "), words)

    def test_the_readme_of_the_folder_names_its_folders(self):
        named = re.findall(r"^[├└]── (\w+)/", (MODULE / "README.md").read_text(encoding="utf-8"), re.M)
        self.assertEqual(sorted(named), sorted(path.name for path in MODULE.iterdir() if path.is_dir() and path.name != "__pycache__"))

    def test_the_front_page_of_the_repository_leads_to_each_language(self):
        page = (ROOT / "README.md").read_text(encoding="utf-8")
        for path in (MODULE / "README.md", GUIDE, *OTHERS.values()):
            self.assertIn(f"({path.relative_to(ROOT).as_posix()})", page)
            self.assertTrue(path.is_file())


class Languages(unittest.TestCase):
    """The other languages say what the English guide says."""

    def pairs(self):
        for language, path in OTHERS.items():
            for english, other in zip(chapters(TEXT), chapters(path.read_text(encoding="utf-8"))):
                yield f"{language}: {english.strip().splitlines()[0]}", english, other

    def test_same_chapters(self):
        for language, path in OTHERS.items():
            self.assertEqual([level for level, _ in headings(path.read_text(encoding="utf-8"))], [level for level, _ in headings(TEXT)], language)

    def test_same_pictures_tables_numbers_and_names(self):
        for where, english, other in self.pairs():
            with self.subTest(chapter=where):
                self.assertEqual(re.findall(r"!\[[^\]]*\w[^\]]*\]\(([^)]+)\)", other), re.findall(r"!\[[^\]]*\]\(([^)]+)\)", english))
                self.assertEqual([line.count("|") for line in other.splitlines() if line.startswith("|")],
                                 [line.count("|") for line in english.splitlines() if line.startswith("|")])
                # 1,105,920 is 1.105.920 in some languages, and in French it has narrow spaces
                numbers = [sorted(re.sub(r"[,\N{NARROW NO-BREAK SPACE}]", ".", n) for n in re.findall(r"\d+(?:[.,:\N{NARROW NO-BREAK SPACE}]\d+)*", text))
                           for text in (other, english)]
                self.assertEqual(*numbers)
                self.assertEqual(*[re.findall(r"\[\^(\w+)\]", text) for text in (other, english)])
                self.assertEqual(*[sorted(re.findall(r"`([^`]+)`", text)) for text in (other, english)])

    def test_they_follow_the_english_text(self):
        """Each chapter of a translation notes the checksum of the English one that it was made from. A new one is written when it was looked through."""
        for language, path in OTHERS.items():
            noted = re.findall(r"<!-- en: (\w+) -->", path.read_text(encoding="utf-8"))
            for n, english in enumerate(chapters(TEXT)):
                self.assertEqual(noted[n] if n < len(noted) else None, checksum(english), f"{path.name}, {english.strip().splitlines()[0]}: translate the change")


class Pictures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.drawn, cls.with_still = {}, set()
        stills, shown, draw = [scenes.still(path.stem) for path in sorted(scenes.STILLS.glob("*.jpg"))], [], scenes.Scene.draw

        def noted(scene, *more):
            shown.append(scene.light)
            draw(scene, *more)
        with mock.patch.object(scenes.Scene, "draw", noted):
            for name, picture in pictures.draw_all():
                kind, data = canvas.encode(picture)
                cls.drawn[name + kind] = data
                if any(light is still for light in shown for still in stills):
                    cls.with_still.add(name + kind)
                shown.clear()

    def test_the_files_show_what_the_program_draws_now(self):
        self.assertEqual({path.name for path in IMAGES.iterdir()}, set(self.drawn), REPAIR)
        for name, data in self.drawn.items():
            with self.subTest(picture=name):
                self.assertTrue(canvas.content((IMAGES / name).read_bytes()) == canvas.content(data), REPAIR)

    def test_the_footnote_names_the_license_that_counts(self):
        """The captions themselves are checked in test_docs_figures.py."""
        notes = dict(re.findall(r"\]\(images/([^)]+)\)\n\n\*\*Figure .*\[\^(\w+)\]$", TEXT, re.M))
        self.assertEqual(notes, {name: "scenes" if name in self.with_still else "drawings" for name in self.drawn})
        for path in (GUIDE, *OTHERS.values()):
            scene, drawing = (re.search(rf"^\[\^{name}\]: (.+)$", path.read_text(encoding="utf-8"), re.M)[1] for name in ("scenes", "drawings"))
            self.assertEqual(["CC0" in scene, "GPL-2.0-or-later" in scene, "CC0" in drawing, "GPL-2.0-or-later" in drawing], [True, True, False, True])

    def test_a_picture_is_the_same_at_each_run(self):
        for name in ("spot", "menu-waveform-settings"):
            (_, again), = pictures.draw_all([name])
            kind, data = canvas.encode(again)
            self.assertTrue(data == self.drawn[name + kind], name)

    def test_the_files_say_nothing_but_the_picture(self):
        files = [*IMAGES.iterdir(), *scenes.STILLS.iterdir()]
        for path in files:
            data = path.read_bytes()
            with self.subTest(file=path.name):
                if path.suffix == ".png":
                    self.assertEqual([name for name, _ in canvas.chunks(data)], [b"IHDR", b"PLTE", b"IDAT", b"IEND"])
                    self.assertEqual(len(data), 8 + sum(12 + len(part) for _, part in canvas.chunks(data)), "nothing behind the end")
                    continue
                at, parts = 2, []
                while parts[-1:] != [0xDA]:
                    self.assertEqual(data[at], 0xFF)
                    parts.append(data[at + 1])
                    at += 2 + struct.unpack_from(">H", data, at + 2)[0]
                self.assertLessEqual(set(parts), {0xE0, 0xDB, 0xC0, 0xC4, 0xDA})  # JFIF, and what is needed to read it
                self.assertEqual(data[4:20], b"\0\x10JFIF\0" + data[11:18] + b"\0\0", "the short head without a small picture")
                self.assertEqual(data.index(b"\xff\xd9", at), len(data) - 2, "nothing behind the end")
        self.assertLess(sum(path.stat().st_size for path in files), 4_000_000)

    def test_the_guide_shows_each_picture_and_says_what_is_on_it(self):
        shown = re.findall(r"!\[([^\]]*)\]\(([^)]+)\)", TEXT)
        self.assertEqual({target for _, target in shown}, {f"images/{name}" for name in self.drawn})
        for words, target in shown:
            self.assertGreater(len(words), 15, target)


class Words(unittest.TestCase):
    NAMED = set(re.findall(r"`([^`]+)`", TEXT))

    @classmethod
    def setUpClass(cls):
        cls.camera = cam.Camera()

    def test_the_tables_have_each_page_row_and_value_of_the_menu(self):
        """In chapter 14, all pages with their rows in their order. The last part is about numbers."""
        *parts, numbers = re.split(r"^### [\d.]+ ", next(chapter for chapter in chapters(TEXT) if chapter.startswith("## 14.")), flags=re.M)[1:]
        self.assertTrue(numbers.startswith("Numbers\n"))
        self.camera.user = 2  # it can refer to both others, so it has the most values
        pages = self.camera.pages()
        titles = [part.splitlines()[0] for part in parts]
        self.assertEqual(titles, [page.title for page in pages if page.title in titles])
        self.assertEqual({page.title for page in pages} - set(titles), {"Center Marker", "User Marker 3", "Marker Size", "Marker Position"})  # they stand in other parts
        rows = [row for part in parts for row in re.findall(r"^\| `([^`]+)` \| ?([^|]*?) ?\|", part, re.M)]
        expected = [row for page in pages for row in page.rows]
        self.assertEqual([name for name, _ in rows], [row.name for row in expected])
        for (name, values), row in zip(rows, expected):
            if row.number is not None:
                self.assertEqual(values, "a number", name)
                continue
            self.assertEqual([value for value in values.split(", ") if value], row.values, name)

    def test_the_ranges_of_the_numbers(self):
        """The table in chapter 14.11."""
        def words(n):
            of, out = self.camera.lib.video_marker_range(n), (C.c_char * 8)()
            for value in (of.lowest, of.highest):
                self.camera.lib.video_number_words(value, of.point, out)
                yield out.value.decode()
        for user in range(3):
            self.camera.user = user
            of = {row.name: row.number for title in ("Frames and Masks", f"User Marker {user + 1}", "Marker Size", "Marker Position") for row in self.camera.page(title).rows
                  if row.number is not None}
            corner = {name: n + 2 for name, n in of.items() if name in ("Horizontal", "Vertical")}  # video_marker_numbers.h
            for line, names, numbers in (("| `Custom Ratio W`", ("Custom Ratio W", "Custom Ratio H"), of), ("| `Width`", ("Width", "Height"), of),
                                         ("| `Magnification (%)`", ("Magnification (%)",), of), ("| `Horizontal`, `Vertical` from the center", ("Horizontal", "Vertical"), of),
                                         ("| `Horizontal`, `Vertical` from the corner", ("Horizontal", "Vertical"), corner)):
                said = re.findall(r"(-?[\d.]+) to (-?[\d.]+)", next(text for text in TEXT.splitlines() if text.startswith(line) and " to " in text))
                for name, pair in zip(names, said if len(said) > 1 else said * 2):
                    self.assertEqual(tuple(words(numbers[name])), pair, name)

    def test_each_button_of_the_quick_row_is_in_the_guide(self):
        seen = set()
        for display in (0, 1):
            for kind in ("Waveform Monitor", "Vectorscope", "Histogram", "CIE Diagram"):
                for side in ("Right", "Left"):
                    self.camera.reset()
                    self.camera.choose("Assistance Functions", {"WFM Function": kind, "WFM: VF": "On"})
                    self.camera.choose("Waveform Settings" if kind[0] in "WH" else "Vectorscope Settings", {"Position": side})
                    for row in (pictures.FIRST_ROW, pictures.WAVEFORM_ROW, pictures.VECTOR_ROW, pictures.LINE_ROW):
                        for free, measure in ((0, 0), (1, 0), (0, 1), (0, 2)):
                            words = []
                            for item in self.camera.row(display, row, free=free, measure=measure):
                                if item.kind == cam.BUTTON:
                                    words.append([])
                                elif item.kind == cam.WORD:
                                    words[-1].append(item.label)
                            seen |= {" ".join(pair).replace("- ", "") for pair in words if pair}
        self.assertLessEqual({"Measuring", "Measure again"}, seen)
        self.assertIn("Line 540", seen)  # the button in the middle of the last row has the number of the line
        seen.remove("Line 540")
        self.assertGreater(len(seen), 21)
        for button in seen:
            first = button.split()[0]
            self.assertTrue(button in self.NAMED or first in ("Size", "Gain") and first in self.NAMED, f"a button that the guide does not explain: {button}")

    def test_the_page_for_a_number_has_the_words_of_the_picture(self):
        code = (cam.VIDEO_SRC / "video_number_page.c").read_text(encoding="utf-8")
        self.assertIn('"Available Range : "', code)
        self.assertIn("'~'", code)
        self.assertIn("Select Line", [row.name for row in self.camera.page("Waveform Settings").rows])
        self.camera.choose("Waveform Settings", {"Type": "Select Line"})
        self.assertEqual(self.camera.line_number(), 540)
        lines = self.camera.lib.video_line_number
        self.assertEqual([lines(65535, high) for high in (1080, 720, 2160, 4320)], [1079, 719, 2158, 4318])
        for number in (1079, 719, 2158, 4318):
            self.assertRegex(TEXT, rf"\b{number}\b")

    def test_the_sizes_on_both_displays(self):
        """Points, and the share of the live picture, from the plan of each diagram."""
        table = [[cell.strip(" `") for cell in line.split("|")[1:-1]] for line in TEXT.splitlines() if re.match(r"\| (Waveform|RGB, YPbPr|Vectorscope) \| `", line)]
        self.assertEqual(len(table), 8)
        for name, sizes, points, *shares in table:
            for size in sizes.replace("`", "").split(", "):
                self.camera.reset()
                self.camera.choose("Assistance Functions", {"WFM: VF": "On", "WFM Function": "Vectorscope" if name == "Vectorscope" else "Waveform Monitor"})
                if name == "Vectorscope":
                    self.camera.choose("Vectorscope Settings", {"Size: LCD/VF": size})
                else:
                    self.camera.choose("Waveform Settings", {"Size: LCD/VF": size, "Type": "Line" if name == "Waveform" else "RGB"})
                for display, (_, _, wide, high) in enumerate((pictures.LIVE, pictures.FINDER_LIVE)):
                    plan = self.camera.plan(display)
                    with self.subTest(diagram=name, size=size, display=display):
                        self.assertEqual(points, f"{plan['w']} x {plan['h']}")
                        self.assertEqual(shares[display], f"{round(100 * plan['w'] / wide)} x {round(100 * plan['h'] / high)} %")

    def test_the_two_kinds_of_gain(self):
        """In the waveform each line stands for fewer levels; in the vectorscope the display shows fewer cells."""
        for value, step in (("1x", "0.8 %"), ("2x", "0.4 %"), ("4x", "0.2 %")):
            self.camera.reset()
            self.camera.choose("Waveform Settings", {"Gain": value})
            self.assertEqual(f"{100 * (8 >> self.camera.plan()['gain']) / 1024:.1f} %", step)
            self.assertIn(f"`{value}` | {100 >> self.camera.plan()['gain']} % | {step} |", TEXT)
            self.assertIn(f"{step} at `{value}`", TEXT)
            self.camera.choose("Assistance Functions", {"WFM Function": "Vectorscope"})
            self.camera.choose("Vectorscope Settings", {"Gain": value})
            plan = self.camera.plan()
            self.assertIn(f"| `{value}` | {plan['columns']} x {plan['lines']}", TEXT)
            self.assertEqual((plan["gain"], plan["memory"]), (0, 256))

    @staticmethod
    def nits(level):
        """SMPTE ST 2084: from a part of the full signal to the brightness."""
        root = level ** (1 / 78.84375)
        return 10000 * (max(root - 0.8359375, 0) / (18.8515625 - 18.6875 * root)) ** (1 / 0.1593017578125)

    def test_the_lines_in_nits(self):
        """The table of the lines, and the four levels in both scales, by SMPTE ST 2084."""
        code = (cam.VIDEO_SRC / "scopes_lines.c").read_text(encoding="utf-8")
        lines = [(int(nits), int(level), gains) for nits, level, gains in re.findall(r"\{(\d+)u, (\d+)u, ((?:ONE|TWO|FOUR)[ |A-Z]*)\}", code)]
        self.assertGreater(len(lines), 9)
        part = TEXT[TEXT.index("### 3.6 "):TEXT.index("### 3.7 ")]
        for gain, name in (("1x", "ONE"), ("2x", "TWO"), ("4x", "FOUR")):
            row = re.search(rf"^\| `{gain}` \| ([\d, ]+) \|$", part, re.M)[1]
            shown = set()
            for lowest in {"1x": ("0%",), "2x": ("0%", "15%", "30%", "45%", "50%"), "4x": ("0%", "15%", "30%", "45%", "50%", "60%", "75%")}[gain]:
                self.camera.reset()
                self.camera.choose("Waveform Settings", {"Gain": gain, "Y Position": lowest})
                plan = self.camera.plan()
                first = plan["percent"] * 1024 // 100 - 1 if plan["percent"] else 0
                shown |= {nits for nits, level, gains in lines if name in gains.split(" | ") and level >= first and 0 <= 127 - ((level - first) >> (3 - plan["gain"])) < plan["lines"]}
            self.assertEqual([int(n) for n in row.split(", ")], sorted(shown), gain)

        for percent, value in re.findall(r"\| (?:about )?(\d+) % \| (?:about )?(\d+) \|", part):
            low, high = (self.nits((int(percent) + more) / 100) for more in (-0.5, 0.5))
            self.assertTrue(0.98 * low <= int(value) <= high, (percent, value, low, high))
        for value, level, _ in lines:
            self.assertAlmostEqual(self.nits(level / 1023), value, delta=max(0.02 * value, 0.05))

    def test_the_panel_and_the_hint(self):
        """The panel shows each page of chapter 14 with its first rows, and the hint names the button that is chosen."""
        for page in self.camera.pages():
            shown = [item.label for item in self.camera.panel(page.title) if item.kind == cam.TEXT]
            self.assertIn(page.title if not page.title.startswith("User Marker ") else "User Markers", [*shown, "User Markers"])
            if page.title == "Assistance Functions":
                self.assertEqual([name for name in shown if name in [row.name for row in page.rows]], [row.name for row in page.rows[:5]])
        for button, word in (("DOF button", "DOF"), ("SET button", "SET"), ("Magnify button", "Magnify")):
            self.camera.choose("Button and Touch", {"Quick Row Button": button})
            self.assertIn(word, [item.label for item in self.camera.hint() if item.kind == cam.TEXT][0])

    def test_the_build_options(self):
        """Chapter 2.3 has all of them, and no other one."""
        named = set(re.findall(r"`(--[\w-]+)`", TEXT[TEXT.index("### 2.3 "):TEXT.index("## 3. ")]))
        flags = {flag for path in (MODULE / "tools").glob("*.py") for flag in re.findall(r'^FLAGS? = .*$', path.read_text(encoding="utf-8"), re.M)}
        self.assertEqual(named, set(re.findall(r'"(--[\w-]+)"', " ".join(flags))))

    def test_the_numbers_of_the_fast_modes(self):
        """Chapter 16.5, 8K MP4 and 4K at 100p and 120p: size of the copy, columns, diagrams a second and pauses, as the C files have them."""
        c = "\n".join((MODULE / name).read_text(encoding="utf-8") for name in (
            "inc/single_pass_canon.h", "src/single_pass_marks.c", "src/single_pass_diagram.c", "src/single_pass_diagram.h", "src/scopes_trace.h", "src/video_rows.c"))
        part = TEXT[TEXT.index("### 16.5 "):TEXT.index("## 17. ")]

        def number(name):
            return int(re.search(rf"^#define {name} (\d+)u", c, re.M)[1])

        for lines in ("LINES_16_9", "LINES_17_9"):
            self.assertIn(f"{number('LIVE_PICTURE_WIDTH')} x {number(lines)}", part)
        every, second = number("SINGLE_PASS_EVERY"), number("SINGLE_PASS_STALE")  # ticks
        self.assertEqual(second, 50)
        self.assertIn(f"About {second // every} a second", part)
        self.assertEqual(number("SINGLE_PASS_PAUSE") / second, 3)
        self.assertEqual(number("SINGLE_PASS_HELD_LONG") / second, 3)
        most = int(re.search(r"Long: each time by an eighth, gone after (\d+) at most", c)[1])
        self.assertIn(f"about {round(most * every / second, 1)} seconds", part)
        self.assertRegex(c, r"one_line \? SINGLE_PASS_ONE_COPY : S\.narrow \? SINGLE_PASS_FOUR_COPIES : SINGLE_PASS_COLUMNS_256")
        self.assertIn(f"| 256, for `Select Line` {number('CELLS')} |", part)  # single_pass_line_write()
        said = re.search(r'held\[\] DATA = "([^"]+)"', c)[1]
        for text in (TEXT, *(path.read_text(encoding="utf-8") for path in OTHERS.values())):
            self.assertIn(f"`{said}`", text)

    def levels(self, gamma, clip, zero, whole):
        """The six ranges of false color in percent of the scale: (first, last)."""
        ranges = (cam.Range * 6)()
        self.camera.lib.false_color_levels(gamma, clip, ranges)
        return [((r.first / 4 - zero) * 100 / whole, (r.last / 4 - zero) * 100 / whole) for r in ranges]

    CURVES = (("Picture Style", 0, 0, 1023), ("Canon Log", 2, 64, 876), ("Canon Log 3", 5, 64, 876), ("HDR PQ", 3, 0, 1023))

    def test_the_reference_levels_are_those_of_false_color(self):
        for name, gamma, zero, whole in self.CURVES:
            line = next(line for line in TEXT.splitlines() if line.startswith(f"| {name} |"))
            for got, (first, last) in zip(re.findall(r"(\d+) %", line), self.levels(gamma, 0, zero, whole)[2:4]):
                self.assertAlmostEqual(int(got), (first + last) / 2, delta=0.7, msg=line)

    def test_the_table_of_false_color(self):
        table = [[cell.strip() for cell in line.split("|")[1:-1]] for line in TEXT.splitlines() if re.match(r"\| (Purple|Blue|Green|Pink|Yellow|Red) ", line)]
        self.assertEqual([row[1].strip("`") for row in table], [word for _, _, _, word in self.camera.false_color()])
        for column, (_, gamma, zero, whole) in enumerate(self.CURVES, 3):
            for row, (first, last) in zip(table, self.levels(gamma, 0, zero, whole)):
                numbers = [int(n) for n in re.findall(r"\d+", row[column])]
                with self.subTest(color=row[0], cell=row[column]):
                    if row[0] == "Purple":
                        self.assertAlmostEqual(numbers[0], last, delta=1.0)
                    elif gamma == 5 and row[0] in ("Yellow", "Red"):  # over all ISO speeds
                        if numbers:
                            red = [self.levels(gamma, clip, zero, whole)[5][0] for clip in range(685, 1023, 37)]
                            self.assertEqual(numbers, [round(min(red)), round(max(red))])
                    else:
                        for got, right in zip(numbers, (first, last)):
                            self.assertAlmostEqual(got, right, delta=0.9)


class Counting(unittest.TestCase):
    """The diagrams in the pictures are calculated by their rule."""

    def setUp(self):
        self.camera = cam.Camera()

    @staticmethod
    def plan(**more):
        return {"kind": cam.WAVEFORM_KIND, "memory": 512, "gain": 0, "percent": 0, "spot": 0, "e0": 0, "e1": 0, "e2": 0, "e3": 0, "line": 0, **more}

    @staticmethod
    def raw(plan, scene):
        """The counts before they are cut at the most that a cell can hold."""
        high = 256 if plan["kind"] == cam.VECTOR_KIND else 128
        cells, second = (cam.U * (plan["memory"] * high))(), (C.c_uint8 * (plan["memory"] * high))()
        lowest = plan["percent"] * 1024 // 100 - 1 if plan["percent"] else 0
        cam.frame().count(scene.points(), scenes.WIDE, scenes.HIGH, scene.curve, plan["kind"], plan["line"], plan["memory"], plan["gain"], lowest, 0, (cam.U * 4)(), cells, second)
        return [cells[y * plan["memory"]:(y + 1) * plan["memory"]] for y in range(high)]

    def test_each_point_is_counted_once(self):
        points, scene = scenes.WIDE * scenes.HIGH, scenes.interview()
        for plan, times in ((self.plan(), 1), (self.plan(kind=cam.RGB_KIND), 3), (self.plan(kind=cam.YPBPR_KIND), 3),
                            (self.plan(kind=cam.VECTOR_KIND, memory=256), 0.5)):  # a color for two points
            self.assertEqual(sum(map(sum, self.raw(plan, scene))), times * points)
        self.assertEqual({sum(column) for column in zip(*self.raw(self.plan(), scene))}, {4 * scenes.HIGH}, "each column has its part of the frame")
        inside = self.plan(gain=2, percent=30)  # what is above the range is left out: 30 to 55 %
        levels = scenes.interview().points()
        lumas = ((871 * levels[i] + 2929 * levels[i + 1] + 296 * levels[i + 2] + 2048) >> 12 for i in range(0, 3 * points, 3))
        self.assertEqual(sum(map(sum, self.raw(inside, scene))), sum(luma < 306 + 256 for luma in lumas))

    def test_select_line_counts_one_line_of_the_picture(self):
        scene, line = scenes.interview(), 880
        cells = self.raw(self.plan(kind=cam.LINE_KIND, line=line), scene)
        self.assertEqual({sum(column) for column in zip(*cells)}, {4})
        levels = scene.points()[3 * line * scenes.WIDE:3 * (line + 1) * scenes.WIDE]
        for x in range(0, 512, 7):
            rows = sorted(127 - ((871 * levels[i] + 2929 * levels[i + 1] + 296 * levels[i + 2] + 2048 >> 12) >> 3) for i in range(12 * x, 12 * x + 12, 3))
            self.assertEqual([y for y in range(128) for _ in range(cells[y][x])], rows)

    def test_a_ramp_is_a_straight_line(self):
        ramp = scenes.Signal(*((level,) * 3 for level in range(1024)))
        for x, column in enumerate(zip(*self.raw(self.plan(), ramp))):
            self.assertEqual([y for y, n in enumerate(column) if n], [127 - x // 4])

    def test_a_gray_field_has_one_level(self):
        field = scenes.Signal((512,) * 3)
        self.assertEqual([y for y, line in enumerate(self.raw(self.plan(), field)) if any(line)], [63])
        self.assertEqual([y for y, line in enumerate(self.raw(self.plan(gain=2, percent=30), field)) if any(line)], [127 - (512 - 306) // 2])
        scope = self.raw(self.plan(kind=cam.VECTOR_KIND, memory=256), field)
        self.assertEqual([(y, x) for y in range(256) for x in range(256) if scope[y][x]], [(127, 128)])

    def test_the_parade_of_a_neutral_field_has_three_equal_parts(self):
        for line in self.raw(self.plan(kind=cam.RGB_KIND), scenes.Signal((300,) * 3, (700,) * 3)):
            self.assertEqual(line[:128], line[128:256])
            self.assertEqual(line[:128], line[256:384])
            self.assertFalse(any(line[384:]))

    def test_a_color_bar_falls_into_the_boxes_of_the_c_code(self):
        self.camera.choose("Assistance Functions", {"WFM Function": "Vectorscope"})
        log = scenes.Signal(*(tuple(64 + 657 * (v > 0) for v in colour) for colour in scenes.BAR_COLOURS))  # 75 % of 64 to 940
        log.curve = scenes.LOG3
        for chart in (scenes.BARS, log):
            self.camera.choose("Vectorscope Settings", {"Scale": "On"})
            gray = scenes.Signal((500,) * 3)
            gray.curve = chart.curve
            lines = self.camera.diagram(gray).cells
            self.camera.choose("Vectorscope Settings", {"Scale": "Off"})
            self.in_boxes(self.camera.diagram(chart).cells, lines)

    def in_boxes(self, trace, lines):
        places = [(y, x) for y in range(256) for x in range(256) if trace[y][x] and (abs(y - 127) > 8 or abs(x - 128) > 8)]
        self.assertEqual(len(places), 6)
        for y, x in places:  # in the very middle: a side of the box five cells away in each of the four directions
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                self.assertEqual(lines[y + 5 * dy][x + 5 * dx], 255, (y, x))

    def test_with_a_gain_the_lowest_line_stays_free(self):
        self.camera.choose("Waveform Settings", {"Size: LCD/VF": "2x", "Gain": "2x", "Y Position": "15%"})
        diagram = self.camera.diagram(scenes.green_screen())
        self.assertEqual((diagram.lines, diagram.h), (127, 256))
        paper = canvas.Canvas(512, 256, (9, 9, 9))
        diagram.draw(paper, 0, 0, 512, 256, opacity=255)
        self.assertEqual([y for y in range(256) if set(paper.rows[y]) == {9}], [254, 255])

    def test_the_marks_of_the_first_waveform_stand_on_their_levels(self):
        caption = next(line for line in TEXT.splitlines() if "Each dot below" in line)
        for name, percent in re.findall(r"\*\*(\w)\*\* [^*]*?(\d+) %", caption):
            x, y, *_ = scenes.PLACES[name]
            self.assertAlmostEqual(scenes.interview().level(x / 1024, y / 576) / 10.23, int(percent), delta=0.6, msg=name)

    def test_the_numbers_of_the_comparison(self):
        """Chapters 13.2 and 13.3: what follows from the sizes. The times and the test on a camera are measured values."""
        points, copy = scenes.WIDE * scenes.HIGH, 1024 * 576
        for number in (points, points // 2, copy // 4, copy // 2):
            self.assertIn(f"{number:,}", TEXT)
        self.assertEqual((points / (copy // 4), round(points / copy)), (15, 4))
        self.assertAlmostEqual(24 * 14 / 1000, 1 / 3, delta=0.01)

    def test_the_spot_is_a_color_of_its_own(self):
        self.camera.choose("Waveform Settings", {"Type": "Line+Spot", "Scale": "Off"})
        red = {x for line in self.camera.diagram(scenes.interview()).cells for x, value in enumerate(line) if value == 255}
        self.assertEqual((min(red), max(red)), (916 // 4, 1132 // 4))


class Light(unittest.TestCase):
    """From a still to a frame."""

    def setUp(self):
        self.curve = cam.frame().curve_at
        self.camera = cam.Camera()

    def test_the_curves_meet_the_levels_of_false_color(self):
        for curve, gamma in ((scenes.NORMAL, 0), (scenes.LOG3, 5)):
            ranges = (cam.Range * 6)()
            self.camera.lib.false_color_levels(gamma, 0, ranges)
            for stops, r in zip((0, 1), ranges[2:4]):
                level = 4 * 1023 * self.curve(curve, scenes.CARD * 2 ** stops)
                self.assertTrue(r.first <= level <= r.last, (curve, stops, level))

    def test_the_curves_rise_without_a_step(self):
        for curve, most in ((scenes.NORMAL, 1.9), (scenes.LOG3, 14.4)):
            levels = [self.curve(curve, most * (n / 2000) ** 2) for n in range(2001)]
            steps = [b - a for a, b in zip(levels, levels[1:])]
            self.assertGreaterEqual(min(steps), 0)
            self.assertLess(max(steps), 0.003)
        self.assertAlmostEqual(self.curve(scenes.NORMAL, 1.9), 1.0, places=6)
        self.assertEqual(self.curve(scenes.NORMAL, 5.0), 1.0)

    def test_exposure_is_in_stops_of_light_and_clips(self):
        field = scenes.Scene(scenes.field(*((0.1,) * 3,) * 4), grain=0.0)
        for stops in (-2, 0, 2):
            self.assertAlmostEqual(field.lit(stops).points()[0], 1023 * self.curve(scenes.NORMAL, 0.1 * 2 ** stops), delta=1)
        self.assertEqual(set(field.lit(5).points()[:300]), {1023})

    def test_the_noise_has_the_middle_of_the_light(self):
        field = scenes.Scene(scenes.field(*((scenes.CARD,) * 3,) * 4))
        levels = field.points()[:300000]
        middle = sum(levels) / len(levels)
        self.assertAlmostEqual(middle, 1023 * self.curve(scenes.NORMAL, scenes.CARD), delta=0.5)
        self.assertTrue(1 < (sum((v - middle) ** 2 for v in levels) / len(levels)) ** 0.5 < 5)

    def test_the_gray_card_of_the_interview_reads_as_the_guide_says(self):
        left, top, right, bottom = (int(a * b) for a, b in zip(scenes.CARD_AREA, (scenes.WIDE, scenes.HIGH) * 2))
        for scene, percent in ((scenes.interview(), 40), (scenes.interview().log3(), 33)):
            levels, zero, whole = scene.points(), *((0, 1023) if scene.curve == scenes.NORMAL else (64, 876))
            rows = [levels[3 * (y * scenes.WIDE + left):3 * (y * scenes.WIDE + right)] for y in range(top, bottom, 8)]
            for c in range(3):
                mean = sum(sum(row[c::3]) for row in rows) / sum(len(row) // 3 for row in rows)
                self.assertAlmostEqual((mean - zero) * 100 / whole, percent, delta=1.0)


class Files(unittest.TestCase):
    def test_a_jpeg_file_shows_what_was_drawn(self):
        paper = canvas.Canvas(37, 21, (40, 90, 160))
        paper.rect(8, 8, 16, 8, (200, 60, 30))
        out = (C.c_uint8 * 9000)()
        size = cam.frame().jpeg_write(b"".join(paper.rows), 37, 21, 95, out, 9000)
        self.assertLess(size, 9000)
        found, levels = (cam.U * 2)(), (C.c_uint16 * (3 * 37 * 21))()
        self.assertEqual(cam.frame().still_read(out, size, found, levels, len(levels)), 1)
        self.assertEqual(tuple(found), (37, 21))
        for got, right in zip(levels, b"".join(paper.rows)):
            self.assertAlmostEqual(got / 16, right, delta=6)
        for end in range(2, size - 2, 7):  # a file that ends too early is refused
            self.assertEqual(cam.frame().still_read(out, end, found, levels, len(levels)), 0, end)
        self.assertEqual(cam.frame().still_read(out, size, found, levels, len(levels) - 1), 0, "no room")
        for at in range(0, size, 3):  # and with a wrong byte it is refused or read, but nothing outside is touched
            damaged = (C.c_uint8 * size)(*out[:size])
            damaged[at] ^= 0xFF
            guard = (C.c_uint16 * (len(levels) + 64))(*[7] * (len(levels) + 64))
            cam.frame().still_read(damaged, size, found, guard, len(levels))
            self.assertEqual(set(guard[len(levels):]), {7})
        for wide, high, quality in ((0, 21, 90), (37, 0, 90), (37, 21, 0), (37, 21, 101), (9000, 21, 90)):
            self.assertEqual(cam.frame().jpeg_write(b"".join(paper.rows), wide, high, quality, out, 9000), 0)

    def test_a_word_that_does_not_fit_stops_the_program(self):
        paper = canvas.Canvas(100, 40, (0, 0, 0))
        paper.text(5, 20, "Gain", 14, (255, 255, 255))
        for x, y, words, more in ((5, 20, "Waveform Monitor", {}), (80, 20, "Gain", {}), (5, 38, "Gain", {}), (5, 20, "Gain", {"room": 20})):
            with self.assertRaises(ValueError):
                paper.text(x, y, words, 14, (255, 255, 255), **more)

    def test_a_word_of_the_menu_that_is_gone_stops_the_program(self):
        camera = cam.Camera()
        for page, choice in (("Waveform Settings", {"Gain": "8x"}), ("Waveform Settings", {"Zoom": "2x"}), ("Other Settings", {"Gain": "2x"})):
            with self.assertRaises((ValueError, StopIteration)):
                camera.choose(page, choice)


if __name__ == "__main__":
    unittest.main()
