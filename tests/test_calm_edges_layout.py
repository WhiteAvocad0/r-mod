"""The border of Calm Edges (src/experimental/is_calm_edges): what other code may include of it, what it includes of other code, where Canon's
part is declared, and that an image is made from exactly its files."""
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
EXPERIMENTAL = ROOT / "src" / "experimental"
MODULE, XPAN = EXPERIMENTAL / "is_calm_edges", EXPERIMENTAL / "xpan"
SRC, INC = MODULE / "src", MODULE / "inc"
for _path in (ROOT / "tools", XPAN / "tools", MODULE / "tools"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import calm_edges as ce  # noqa: E402
import xpan_build  # noqa: E402

BORDER = "calm_edges_entry.h"
OF_XPAN = {"root_native.h"}  # is R Mod active after this start?
CODE = (".c", ".h", ".S", ".inc")


def text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def includes(source: str) -> set[str]:
    return set(re.findall(r'^\s*#\s*include\s*"(?:[^"]*/)?([^"/]+)"', source, re.M))


def canons(source: str) -> list[str]:
    """What a header declares that is Canon's: a name of its addresses, a table of its functions, an address in its ROM or among the registers."""
    source = re.sub(r"/\*.*?\*/|//[^\n]*", " ", source, flags=re.S)
    found = re.findall(r"\bCANON_\w+|\bstruct \w+_api\b|\bcanon_names\.h\b", source)
    return found + [n for n in re.findall(r"\b0x[0-9A-Fa-f]+", source) if 0xC0000000 <= int(n, 16) < 0xFFFFFFFF]


class Border(unittest.TestCase):
    def test_other_code_includes_only_the_header_for_it(self):
        inside = {path.name for folder in (SRC, INC) for path in folder.iterdir()}
        users = []
        for path in (ROOT / "src").rglob("*"):
            if path.suffix in CODE and not path.is_relative_to(MODULE):
                self.assertLessEqual(inside & includes(text(path)), {BORDER}, path)
                users += [path.name] * (BORDER in includes(text(path)))
        self.assertEqual(sorted(users), ["feature_pages.c", "sound_worker.c"])
        self.assertEqual((includes(text(INC / BORDER)), canons(text(INC / BORDER))), (set(), []))

    def test_no_file_of_it_lies_in_xpan(self):
        self.assertEqual([path.name for path in XPAN.rglob("*") if re.match(r"calm[-_]edges", path.name)], [])

    def test_it_includes_one_header_of_xpan_and_no_more(self):
        inside = {path.name for folder in (SRC, INC) for path in folder.iterdir()}
        outside = {name for folder in (SRC, INC) for path in folder.iterdir() for name in includes(text(path)) - inside}
        self.assertEqual(outside, OF_XPAN | {"canon_names.h", "observer-source.h"})  # Canon's names for all code; written by the build
        self.assertTrue(all((XPAN / name).is_file() for name in OF_XPAN))

    def test_a_header_of_the_code_declares_nothing_of_canon(self):
        for path in SRC.glob("*.h"):
            self.assertEqual(canons(text(path)), [], path.name)
        for bad in ("#define A CANON_LENS_THERE", "struct ce_log_api {", '#include "../../../r5_221/canon_names.h"', "#define UNIT 0xD9005000u"):
            self.assertNotEqual(canons(bad), [], bad)
        self.assertEqual(canons("/* CANON_LENS_THERE */ enum { CALM_EDGES_RESULT_CANON = 0x400u };"), [])


class Files(unittest.TestCase):
    def test_the_folder_has_only_these_parts(self):
        self.assertLessEqual({path.name for path in MODULE.iterdir()}, {"src", "inc", "tools", "tests", "docs", "README.md"})

    def test_an_image_is_made_from_all_of_its_files_and_from_no_test(self):
        inside = {path.resolve() for path in xpan_build._tracked_input_paths() if path.resolve().is_relative_to(MODULE)}
        self.assertEqual(inside, {path for folder in ("src", "inc", "tools") for path in (MODULE / folder).iterdir() if path.is_file()})
        self.assertEqual(inside, set(ce.INPUTS))

    def test_the_readme_names_each_file(self):
        rows = "".join(re.findall(r"^\| (`.+?) \|", text(MODULE / "README.md"), re.M))
        for path in ce.INPUTS:
            self.assertRegex(rows, rf"`(?:\w+/)?{re.escape(path.name)}`")

    def test_the_packaged_app_looks_into_its_tools(self):
        self.assertIn('for name in ("xpan", "is_calm_edges")', text(ROOT / "packaging" / "r-mod-assistant.spec"))


if __name__ == "__main__":
    unittest.main()
