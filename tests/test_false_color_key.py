# SPDX-License-Identifier: GPL-2.0-or-later
"""--false-color-key: the key to the colours, and the dialog of Canon's window system that shows it.

The option, the admission and the checks on a linked image. What the C files do is tested in src/experimental/video_tools/tests.
"""
from pathlib import Path
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
XPAN_SRC = ROOT / "src" / "experimental" / "xpan"
VIDEO_SRC = ROOT / "src" / "experimental" / "video_tools" / "src"
for _path in (ROOT / "tools", XPAN_SRC / "tools", VIDEO_SRC.parent / "tools", ROOT / "tests"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import canon_names  # noqa: E402
import false_color as fc  # noqa: E402
import false_color_key as fk  # noqa: E402
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
import xpan_build  # noqa: E402


class _Numbers:
    def __getattr__(self, name):
        return canon_names.NAMES[name].number


N = _Numbers()


class Builder(unittest.TestCase):
    def test_choice_and_defines(self):
        self.assertEqual((fk.admit(None), fk.defines("off"), fk.defines("on")), ("off", [], ["-DR5_FALSE_COLOR_KEY=1"]))
        with self.assertRaisesRegex(ValueError, "unknown --false-color-key 'both'"):
            fk.admit("both")
        with self.assertRaisesRegex(ValueError, "need --false-color-key"):
            fk.facts("off")

    def test_only_with_the_colours_and_without_the_crop(self):
        for crop in (False, True):
            with self.assertRaisesRegex(ValueError, "--false-color-key needs --false-color"):
                xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, false_color_key="on", shutter_count="total", crop=crop)
        with self.assertRaisesRegex(ValueError, "without the XPan crop"):
            xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, false_color_key="on", false_color="lcd", crop=True)

    def test_it_brings_no_hook(self):
        got = xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, false_color="lcd", false_color_key="on")
        self.assertEqual([h["destination"] for h in got.hooks], ["root_peer_shim", "export_refresh_precopy"])

    def test_the_guard_pages_hold_canon_s_functions_and_the_table(self):
        contract, _, _ = feature_contract.load_hooks(optional_extensions=(fc.GUARD_EXTENSION, fk.GUARD_EXTENSION), crop=False)
        pages = {int(p, 16) for p in contract["source_guard_pages"]}
        names = ("QUEUE_COUNT", "GUI_TIMER", "DIALOG_CREATE", "DIALOG_PASS_KEYS", "DIALOG_PLACE", "DIALOG_SHOW", "DIALOG_DRAW", "DIALOG_DELETE")
        self.assertEqual(fk.CALLS, tuple(getattr(N, name) for name in names))
        self.assertLessEqual({a & ~4095 for a in (*fk.CALLS, *range(N.DIALOGS, N.DIALOGS + 4 * 622, 4))}, pages)

    def test_the_other_firmwares_say_that_it_is_missing(self):
        self.assertIn("2.2.0", firmware_tables.Choice(None, {"false_color": "lcd", "false_color_key": "on"}).left_out)
        with self.assertRaisesRegex(ValueError, "windows of its GUI has not been compared"):
            firmware_tables.Choice("2.2.0", {"false_color": "lcd", "false_color_key": "on"})


class LinkedImage(unittest.TestCase):
    def image(self):
        start = 0x199000
        symbols = {"_resident_start": start, "_resident_data_end": start + 0x1000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000,
                   "_bss_objects_end": 0x1A2000, "false_color_key_state": 0x1A0100, "live_table": 0x1A0800, "live_dialog_api": start + 0x100,
                   **{name: start + 0x200 for name in fk.SYMBOLS if name not in (*fk.OBJECTS, "live_table", "live_dialog_api")}}
        data = bytearray(0x2000)
        struct.pack_into("<11I", data, 0x140, start + 0x401, start + 0x411, start + 0x421, *fk.CALLS)
        return data, symbols, {**fk.OBJECTS, "live_table": fk.TABLE_BYTES}

    def verify(self, data, symbols, sizes, left=600_000):
        return fk.verify_linked(bytes(data), symbols, sizes, fk.facts("on"), minimum_user_left=524_304, remaining_user_bytes=left)

    def test_accepts_the_image_and_says_that_no_camera_has_run_it(self):
        record = self.verify(*self.image())
        self.assertEqual((record["choice"], record["hardware_verified"], record["table_address"]), ("on", False, 0x1A0800))

    def test_with_the_pages_in_the_menu_the_table_has_a_place_more_for_each(self):
        data, symbols, sizes = self.image()
        def verify(more, **options):
            fk.verify_linked(bytes(data), symbols, {**sizes, "live_table": sizes["live_table"] + 4 * more}, fk.facts("on"), page=True, minimum_user_left=1,
                             remaining_user_bytes=2, **options)
        for pages, options in ((7, {}), (9, {"row": True}), (15, {"markers": True})):  # tests/test_page_room.cpp of the module: as many as there are
            verify(pages, **options)
            with self.assertRaisesRegex(ValueError, "live_table outside owned BSS"):
                verify(pages - 1, **options)
        good = "".join(f"         U {n}\n" for n in fk.IMPORTS["false_color_key"])
        fk.check_object("false_color_key", good + "         U video_setting_is\n", "", page=True)
        with self.assertRaisesRegex(ValueError, "unexpected imports"):
            fk.check_object("false_color_key", good, "", page=True)

    def test_refuses_drift(self):
        data, symbols, sizes = self.image()
        for i in range(11):
            bad = bytearray(data)
            bad[0x140 + 4 * i] ^= 1
            with self.assertRaisesRegex(ValueError, "API table"):
                self.verify(bad, symbols, sizes)
        for s, z, left, message in (
            ({k: v for k, v in symbols.items() if k != "live_table"}, sizes, 600_000, "symbols missing"),
            (symbols, {**sizes, "live_table": 2488}, 600_000, "live_table outside owned BSS"),
            ({**symbols, "false_color_key_state": 0x1A0102}, sizes, 600_000, "owned BSS"),
            ({**symbols, "live_dialog_step": 0x1B0000}, sizes, 600_000, "outside resident"),
            (symbols, sizes, 1, "heap floor"),
        ):
            with self.assertRaisesRegex(ValueError, message):
                self.verify(data, s, z, left)

    def test_object_check(self):
        for name, imports in fk.IMPORTS.items():
            good = "".join(f"         U {n}\n" for n in (*imports, "canon_gui_mode"))
            fk.check_object(name, good, "ldr r0, [pc]")
            with self.assertRaisesRegex(ValueError, "unexpected imports of .*memset"):
                fk.check_object(name, good + "         U memset\n", "")
            with self.assertRaisesRegex(ValueError, "movt"):
                fk.check_object(name, good, "  movt\tr0, #57471")


if __name__ == "__main__":
    unittest.main()
