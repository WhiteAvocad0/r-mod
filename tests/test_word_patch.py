# SPDX-License-Identifier: GPL-2.0-or-later
"""A patch of one word of data (code_patch.h CODE_PATCH_WORD): an address that Canon's code loads leads to data of R Mod.

Host tests only: code_patch.c compiled for the host, and the checks of the builder. No ROM is needed.
"""
import ctypes as C
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
XPAN_SRC = ROOT / "src" / "experimental" / "xpan"
for _path in (ROOT / "tools", XPAN_SRC / "tools"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import canon_names  # noqa: E402
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
from host_cc import find_host_cc  # noqa: E402

PAGE, WORD, JUMP = 0xE0500000, 0xE0500E70, 0xE0500E00
START, END, DATA = 0x199000, 0x1A0000, 0x19A000  # R Mod's initialized part, and its data in it
OLD = bytes.fromhex("44332211")
OK, LAYOUT, SOURCE, OVERLAP = 0, 2, 3, 4  # enum code_patch_error


class Patch(C.Structure):
    _fields_ = [(n, C.c_uint32) for n in ("va", "destination", "length")] + [("before", C.c_uint8 * 16)]


def patch(va=WORD, destination=DATA, before=OLD, length=None):
    return Patch(va, destination, len(before) if length is None else length, (C.c_uint8 * 16)(*before))


class OnTheCamera(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="r5-word-patch-")
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.libs = {}
        for name, more in (("with", [feature_contract.WORD_DEFINE]), ("without", [])):
            out = Path(cls.tmp.name) / (name + ".so")
            subprocess.run([find_host_cc(), "-shared", "-fPIC", "-std=c11", "-Wall", "-Wextra", "-Werror", *more,
                            str(XPAN_SRC / "code_patch.c"), "-o", str(out)], check=True)
            cls.libs[name] = C.CDLL(str(out))

    def apply(self, *patches, page=None, build="with"):
        """The answer and the page after it."""
        if page is None:
            page = bytearray(4096)
            page[WORD - PAGE:WORD - PAGE + 4] = OLD
        memory = (C.c_uint8 * 4096)(*page)
        answer = self.libs[build].code_patch_apply(memory, PAGE, (Patch * len(patches))(*patches), len(patches), START, END)
        return answer, bytes(memory), bytes(page)

    def test_only_the_word_changes_and_it_holds_the_address_alone(self):
        answer, page, before = self.apply(patch())
        self.assertEqual(answer, OK)
        self.assertEqual(page[WORD - PAGE:WORD - PAGE + 4], DATA.to_bytes(4, "little"))
        self.assertEqual(page[:WORD - PAGE] + page[WORD - PAGE + 4:], before[:WORD - PAGE] + before[WORD - PAGE + 4:])

    def test_another_old_word_is_refused_each_time_and_the_right_one_is_taken_again(self):
        wrong = bytearray(4096)
        for _ in range(3):  # for as long as it is wrong
            answer, page, before = self.apply(patch(), page=wrong)
            self.assertEqual((answer, page), (SOURCE, before))
        self.assertEqual(self.apply(patch())[0], OK)

    def test_addresses_that_do_not_fit(self):
        for text, bad in (("place not at a multiple of 4", patch(va=WORD + 2)), ("place outside Canon's program", patch(va=0xE1000000)),
                          ("place in RAM", patch(va=0x1000)), ("data below R Mod", patch(destination=START - 4)),
                          ("data behind R Mod's initialized part", patch(destination=END)),
                          ("the address of a function", patch(destination=DATA | 1)), ("half a word", patch(length=2)),
                          ("six bytes", patch(length=6))):
            with self.subTest(text):
                answer, page, before = self.apply(bad)
                self.assertEqual((answer, page), (LAYOUT, before))

    def test_beside_a_jump_and_over_one(self):
        jump = patch(JUMP, DATA | 1, bytes(8))
        answer, page, _ = self.apply(jump, patch())
        self.assertEqual(answer, OK)
        self.assertEqual(page[JUMP - PAGE:JUMP - PAGE + 8], bytes.fromhex("dff800f0") + (DATA | 1).to_bytes(4, "little"))
        self.assertEqual(page[WORD - PAGE:WORD - PAGE + 4], DATA.to_bytes(4, "little"))
        over = patch(WORD - 4, DATA | 1, bytes(4) + OLD)
        answer, page, before = self.apply(over, patch())
        self.assertEqual((answer, page), (OVERLAP, before))

    def test_an_image_without_such_a_word_does_not_know_it(self):
        answer, page, before = self.apply(patch(), build="without")
        self.assertEqual((answer, page), (LAYOUT, before))


class InTheBuilder(unittest.TestCase):
    def test_the_define_comes_only_with_a_word(self):
        self.assertEqual(feature_contract.defines([{"length": 8}, {"length": 10}]), [])
        self.assertEqual(feature_contract.defines([{"length": 8}, {"length": 4}]), [feature_contract.WORD_DEFINE])

    def test_windows(self):
        for address, count in ((WORD, 4), (JUMP, 8), (JUMP + 2, 10), (JUMP, 16)):
            feature_contract._check_window(address, bytes(count))
        for address, count, why in ((WORD + 2, 4, "unaligned word"), (JUMP, 6, "window size"), (JUMP, 18, "window size"),
                                    (JUMP + 2, 8, "unaligned far literal"), (JUMP, 2, "window size")):
            with self.subTest(address=hex(address), count=count), self.assertRaisesRegex(ValueError, why):
                feature_contract._check_window(address, bytes(count))

    def test_on_another_firmware(self):
        name = canon_names.Name("X", "place", "0xE0500E70", "")
        for va, why in ((0xE0500E74, None), (0xE0500E76, "not at a multiple of 4")):
            values = {name.symbol: va, "canon_code_e0500000": PAGE}
            with mock.patch.object(canon_names, "named", return_value=name):
                answer = firmware_tables.check_hooks([{"va": hex(WORD), "length": 4, "destination": "x"}], values, {"tables": 4})
            self.assertEqual(answer, None) if why is None else self.assertIn(why, answer)


if __name__ == "__main__":
    unittest.main()
