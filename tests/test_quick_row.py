# SPDX-License-Identifier: GPL-2.0-or-later
"""--quick-row: buttons for the diagrams over the live picture, by a finger or by keys, and a diagram that a finger moves.

The option, the hook and the checks on a linked image. What the C files do is tested in src/experimental/video_tools/tests.
"""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import test_video_page as pages  # noqa: E402
from test_scopes import build_mod, feature_contract, firmware_tables, sco, xpan_build  # noqa: E402

import canon_names  # noqa: E402
import quick_row as qr  # noqa: E402
import screenshot  # noqa: E402
import video_page as vp  # noqa: E402


class Option(unittest.TestCase):
    def test_it_needs_the_pages(self):
        with self.assertRaisesRegex(ValueError, "--quick-row needs --video-menu: The row changes"):
            build_mod.build_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), profile="extras", scopes="on", quick_row="on")
        with self.assertRaisesRegex(ValueError, "--quick-row needs --video-menu"):
            xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, scopes="on", quick_row="on")
        self.assertEqual((qr.admit(None), qr.defines("off"), qr.defines("on")), ("off", [], ["-DR5_QUICK_ROW=1"]))
        with self.assertRaisesRegex(ValueError, "unknown --quick-row"):
            qr.admit("yes")
        with self.assertRaisesRegex(ValueError, "facts of the quick row"):
            qr.facts("off", screenshot=False)

    def hooks(self, **options):
        return {h["destination"] for h in xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, scopes="on", video_menu="on",
                                                                    **options).hooks}

    def test_one_hook_and_with_the_screenshot_none(self):
        plain, shot = self.hooks(), self.hooks(screenshot="rate")
        self.assertEqual(self.hooks(quick_row="on") - plain, {"quick_touch_entry"})
        self.assertEqual(self.hooks(quick_row="on", screenshot="rate"), shot)
        self.assertIn(qr.SCREENSHOT_ENTRY, shot)
        self.assertEqual([h[:3] for h in screenshot.HOOKS if h[3] == qr.SCREENSHOT_ENTRY], [qr.HOOK[:3]])
        own = [{"va": hex(qr.HOOK[0]), "length": 8, "original_hex": qr.HOOK[2], "destination": qr.HOOK[3]}]
        for hooks, selected, shot in ((own, False, False), ([], True, False), (own, True, True), ([{**own[0], "length": 4}], True, False)):
            with self.assertRaisesRegex(ValueError, "disagrees"):
                qr.check_hooks(hooks, selected=selected, screenshot=shot)

    def test_the_guard_pages(self):
        for shot in (False, True):
            contract, _, _ = feature_contract.load_hooks(optional_extensions=(qr.extension(shot),), crop=False)
            self.assertLessEqual({qr.HOOK[0] & ~4095, canon_names.NAMES["GUI_POST_EVENT"].number & ~4095}, {int(p, 16) for p in contract["source_guard_pages"]})

    def test_only_firmware_2_2_1(self):
        for firmware in firmware_tables.known():
            self.assertIn("quick_row", firmware.not_yet)

    def test_imports(self):
        good = "".join(f"         U {n}\n" for n in (*qr.IMPORTS["quick_keys"], "canon_x"))
        qr.check_object("quick_keys", good, "")
        for bad, code in ((good + "         U memcpy\n", ""), ("", ""), (good, "movt r0, #1")):
            with self.assertRaises(ValueError):
                qr.check_object("quick_keys", bad, code)
        self.assertEqual((qr.marker_imports("video_panel_lines", True), qr.marker_imports("video_panel_lines", False)), ({"video_row_shows"}, set()))
        usual = "".join(f"         U {n}\n" for n in sco.PAGE_IMPORTS["scopes_look"])
        sco.check_object("scopes_look", usual, "", page=True)
        sco.check_object("scopes_look", usual + "         U video_place\n", "", page=True, row=True)
        with self.assertRaises(ValueError):
            sco.check_object("scopes_look", usual, "", page=True, row=True)


class Linked(unittest.TestCase):
    S = 0x199000
    # The hook of the screenshot as GNU Arm 15.2.1 has assembled and linked it in an image with both options, and the addresses there
    BOTH_AT = dict(combo_gui_dispatch_entry=0x1A6470, quick_touch_take=0x1A5B70, combo_capture_gui=0x19DEE8, combo_hook_ring=0x1BF040, combo_worker_tick=0x1BF444)
    BOTH = bytes.fromhex(
        "2de90f50fff77cfb0028bde80f5018bf70472de93f50eff3008c354cd4f8005405f10105a5f1010303f03f0304eb03134ff0000e0168002918bf4ef0200e4168"
        "b1f5803f28bf4ef0020e89b2294a126841ea024159608168b1f5803f28bf4ef0040e89b2c268b2f5803f28bf4ef0080e41ea02419960204c2168a268914218bf"
        "4ef0010ec9b2d2b241ea02211b4c2268b2f5807f28bf4ef0100ed2b241ea024141ea0e61d960bff35b8f1d60104cc4f80054bff35b8f1ef0220f0fd141683229"
        "03d00f2901d0332908d165466c4624f007018d46f7f7d0fca546ac468cf3008cbde83f500146044808b58368dff810f040f01b0044f41b0074540000d0920000"
        "31804ae0")

    def test_the_hook_for_both_is_the_one_that_the_assembler_makes(self):
        at = self.BOTH_AT
        entry = at[qr.SCREENSHOT_ENTRY]
        self.assertEqual(qr.screenshot_hook_code(entry, at).hex(), self.BOTH.hex())
        data = bytes(entry - self.S) + self.BOTH
        symbols = {**at, "_resident_load_offset": 0, "_resident_start": self.S}
        qr._check_hook(data, symbols, True)
        for word in range(len(self.BOTH) - 20, len(self.BOTH)):  # each byte of the five words
            bad = bytearray(data)
            bad[entry - self.S + word] ^= 1
            with self.subTest(word=word), self.assertRaisesRegex(ValueError, "hook differs"):
                qr._check_hook(bytes(bad), symbols, True)

    def image(self, shot):
        s = self.S
        symbols = {"_resident_start": s, "_resident_data_end": s + 0x2000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000, "_bss_objects_end": 0x1A4000,
                   "root_mod_active": s + 0x410, "quick_row_api": s + 0x300}
        at = 0x1A0000
        for name, size in qr.OBJECTS.items():
            symbols[name], at = at, at + size
        symbols.update({name: s + 0x500 + 4 * i for i, name in enumerate(qr.SYMBOLS) if name not in symbols})
        entry = qr.SCREENSHOT_ENTRY if shot else qr.HOOK[3]
        symbols[entry] = s + 0x800
        data = bytearray(0x2100)
        struct.pack_into("<5I", data, 0x340, s + 7, s + 0x411, s + 9, canon_names.NAMES["GUI_POST_EVENT"].number, qr.HOOK[0] | 1)
        symbols.update(combo_capture_gui=s + 0x900, combo_hook_ring=0x1A2000, combo_worker_tick=0x1A2404)
        code = qr.screenshot_hook_code(s + 0x800, symbols) if shot else qr.hook_code(s + 0x800, symbols["quick_touch_take"])
        data[0x840:0x840 + len(code)] = code
        if not shot:
            patch = struct.pack("<3I", qr.HOOK[0], s + 0x801, 8) + bytes.fromhex(qr.HOOK[2])
            data[0x40:0x40 + len(patch)] = patch
        return data, symbols

    def verify(self, data, symbols, shot, sizes=qr.OBJECTS, left=600_000):
        return qr.verify_linked(bytes(data), symbols, sizes, qr.facts("on", screenshot=shot), screenshot=shot, minimum_user_left=524_304,
                                remaining_user_bytes=left)

    def test_accepts_the_image_and_refuses_drift(self):
        for shot in (False, True):
            data, symbols = self.image(shot)
            self.assertFalse(self.verify(data, symbols, shot)["hardware_verified"])
            places = [(0x340 + 4 * i, "API table") for i in range(5)] + [(0x840 + i, "hook differs") for i in (0, 4, 8, 10, 14, 16)]
            places += [(0x840 + i, "hook differs") for i in range(18, 260, 11)] + [(0x940, "hook differs")] if shot else [(0x840 + i, "hook differs") for i in (18, 24, 32, 36)] + [(0x44, "patch record"), (0x4C, "patch record")]
            for at, message in places:
                bad = bytearray(data)
                bad[at] ^= 1
                with self.subTest(at=hex(at), shot=shot), self.assertRaisesRegex(ValueError, message):
                    self.verify(bad, symbols, shot)
            for change, sizes, left, message in (({"quick_row_items": None}, qr.OBJECTS, 600_000, "missing"),
                                                 ({}, {**qr.OBJECTS, "quick_row_state": 4}, 600_000, "outside owned BSS"),
                                                 ({"quick_menu_step": 0x1A0000}, qr.OBJECTS, 600_000, "outside resident"), ({}, qr.OBJECTS, 1, "heap floor")):
                changed = {k: v for k, v in {**symbols, **change}.items() if v is not None}
                with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                    self.verify(data, changed, shot, sizes, left)

    def test_the_pages_have_one_page_and_one_dialog_more(self):
        image = pages.Linked()
        data, symbols, sizes = image.image()
        sizes = {**sizes, **qr.MENU_OBJECTS, "video_page_state": vp.page_bytes(colors=False, markers=False, row=True), "live_table": sizes["live_table"] + 8}
        for row in (True, False):
            check = lambda: vp.verify_linked(bytes(data), symbols, sizes, vp.facts("on"), row=row, minimum_user_left=1, remaining_user_bytes=2)
            if row:
                check()
            else:
                with self.assertRaisesRegex(ValueError, "outside owned BSS"):
                    check()


if __name__ == "__main__":
    unittest.main()
