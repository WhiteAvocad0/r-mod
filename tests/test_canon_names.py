"""Canon's addresses by name (config/canon_names.tsv, tools/canon_names.py)."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

import build as build_mod  # noqa: E402
import canon_names  # noqa: E402


class Names(unittest.TestCase):
    """The table, the header made from it, and how the sources use both."""

    def test_the_header_is_the_one_of_the_table(self):
        self.assertEqual(canon_names.main(["--check"]), 0)

    def test_a_changed_number_in_one_of_the_two_files_stops_the_build(self):
        with tempfile.TemporaryDirectory() as tmp:
            changed = Path(tmp) / "canon_names.h"
            changed.write_text(canon_names.HEADER.read_text().replace("0x0000A0D4", "0x0000A0D8", 1))
            with mock.patch.object(canon_names, "HEADER", changed), self.assertRaisesRegex(ValueError, "does not fit canon_names.tsv"):
                build_mod.build_image(rom_path=None, startup_wav=Path("a"), shutter_wav=Path("b"), toolchain_dir=Path("t"),
                                      output_dir=Path(tmp) / "out")
            self.assertFalse((Path(tmp) / "out").exists())

    def test_what_each_kind_must_be(self):
        for kind, home, text in (("fixed", "0x00000010", "0x00000011"), ("code", "0xE0000001", "0xE0000002"),
                                 ("place", "0xE0000002", "0xE0000001"), ("ram", "0x00001000", "0x00001002"),
                                 ("number", "0x00000001", "0x1"), ("number", "0x00000001", "0x0000000a"),
                                 ("bytes", "0011", "001122"), ("bytes", "0011", "xx11")):
            name = canon_names.Name("X", kind, home, "")
            name.check(home, "test")
            with self.subTest(kind=kind, text=text), self.assertRaisesRegex(ValueError, "test: X"):
                name.check(text, "test")

    def test_numbers_in_place_of_names(self):
        name = next(n for n in canon_names.NAMES.values() if n.kind == "code")
        self.assertEqual(canon_names.with_numbers(f"a CANON_{name.name}, (CANON_{name.name} + 4), CANON_ASSERT"),
                         f"a {name.number:#x}u, {name.number + 4:#x}u, CANON_ASSERT")
        self.assertEqual(canon_names.spelled(name.number), f"CANON_{name.name}")


if __name__ == "__main__":
    unittest.main()
