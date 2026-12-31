# SPDX-License-Identifier: GPL-2.0-or-later
"""The border of the video tools (src/experimental/video_tools): other code sees only inc/video_tools.h, what is Canon's is declared only in inc, and the page of the files is complete."""
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
MODULE = ROOT / "src" / "experimental" / "video_tools"
SRC, INC = MODULE / "src", MODULE / "inc"
for folder in (ROOT / "tools", MODULE / "tools", ROOT / "src" / "experimental" / "xpan" / "tools"):
    if str(folder) not in sys.path:
        sys.path.insert(0, str(folder))

import xpan_build  # noqa: E402

BORDER = "video_tools.h"
CODE = (".c", ".h", ".S", ".inc")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def includes(source: str) -> list[str]:
    return re.findall(r'^\s*#\s*include\s*"(?:[^"]*/)?([^"/]+)"', source, re.M)


def without_comments(source: str) -> str:
    return re.sub(r"/\*.*?\*/|//[^\n]*", " ", source, flags=re.S)


def canons(source: str) -> list[str]:
    """What a header declares that is Canon's: its names, a table of its functions, an address in its ROM or among the registers."""
    source = without_comments(source)
    found = re.findall(r"\bCANON_\w+", re.sub(r"\bCANON_HISTOGRAM_(?:H|BACK|WAIT|ROW)\b", "", source.replace("R5_CANON_", "")))
    found += re.findall(r"\bstruct \w+_api\b", source) + [name for name in includes(source) if name == "canon_names.h"]
    return found + [n for n in re.findall(r"\b0x[0-9A-Fa-f]+", source) if 0xC0000000 <= int(n, 16) < 0xFFFFFFFF]


class Border(unittest.TestCase):
    def test_other_code_includes_only_the_header_for_it(self):
        inside = {path.name for folder in (SRC, INC) for path in folder.iterdir()}
        users = []
        for path in (ROOT / "src").rglob("*"):
            if path.suffix in CODE and not path.is_relative_to(MODULE):
                self.assertLessEqual(inside & set(includes(text(path))), {BORDER}, path)
                users += [path.name] * (BORDER in includes(text(path)))
        self.assertIn("sound_worker.c", users)

    def test_that_header_needs_no_other_one(self):
        self.assertEqual(includes(text(INC / BORDER)), [])
        self.assertEqual(canons(text(INC / BORDER)), [])

    def test_a_header_of_the_code_declares_nothing_of_canon(self):
        for path in SRC.glob("*.h"):
            self.assertEqual(canons(text(path)), [], path.name)

    def test_what_counts_as_canons(self):
        for bad in ("#define A CANON_SCOPE_MAPS", "struct markers_api {", "extern const struct markers_api markers_api;", '#include "../../../r5_221/canon_names.h"', "#define UNIT 0xD0320000u",
                    "#define CANON_HISTOGRAM_SHOW 1"):
            self.assertNotEqual(canons(bad), [], bad)
        for good in ("/* CANON_SCOPE_MAPS */", "#define ON 0x80000000u", "#ifndef R5_CANON_HISTOGRAM_H", "#define CANON_HISTOGRAM_BACK 10u"):
            self.assertEqual(canons(good), [], good)

    def test_each_table_stands_in_the_header_with_its_name(self):
        for path in INC.glob("*.h"):
            if path.name != BORDER:
                self.assertEqual(re.findall(r"^struct (\w+)_api \{", text(path), re.M), [path.name.removesuffix("_canon.h")])
                self.assertLessEqual(set(includes(text(path))), {"canon_names.h"} | {other.name for other in INC.glob("*_canon.h")})
        self.assertEqual([path.name for path in INC.iterdir() if path.suffix != ".h"], [])

    def test_the_module_has_only_its_folders(self):
        self.assertLessEqual({path.name for path in MODULE.iterdir()}, {"src", "inc", "tools", "tests", "docs", "README.md", ".clang-tidy"})
        self.assertEqual([path.name for path in SRC.iterdir() if path.suffix not in CODE], [])

    def test_an_image_names_each_file_among_its_inputs(self):
        inputs = {path.resolve() for path in xpan_build._tracked_input_paths()}
        self.assertEqual([path.name for folder in (SRC, INC) for path in folder.iterdir() if path.resolve() not in inputs], [])


class PageOfTheFiles(unittest.TestCase):
    def test_each_file_has_one_row(self):
        page = text(MODULE / "docs" / "files.md")
        self.assertEqual(sorted(re.findall(r"^\| `([^`]+\.(?:c|h|S|inc))` \|", page, re.M)), sorted(path.name for folder in (SRC, INC) for path in folder.iterdir()))

    def test_only_drivers_are_said_to_work_on_the_hardware(self):
        for name, works in re.findall(r"^\| `([^`]+\.(?:c|S|inc))` \| .* \| ([^|]+) \|$", text(MODULE / "docs" / "files.md"), re.M):
            self.assertIn(works, ("**Canon's hardware**",) if "_driver." in name else ("Canon's functions and memory", "only calculation"), name)


if __name__ == "__main__":
    unittest.main()
