# SPDX-License-Identifier: GPL-2.0-or-later
"""--video-menu: R Mod's pages in Canon's Setup menu, their settings and the two files on the card.

The option, the hooks and the checks on a linked image. What the C files do is tested in src/experimental/video_tools/tests.
"""
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_scopes import VIDEO_SRC, build_mod, feature_contract, firmware_tables, vm, xpan_build  # noqa: E402

import canon_names  # noqa: E402
import scopes as sco  # noqa: E402
import shutter_count as shc  # noqa: E402
import video_page as vp  # noqa: E402


def row(kind, item, properties):
    """A row in the form in which Canon keeps it: a head, then its properties."""
    words = [kind | len(properties) << 16, item, 92 + 52 * (item - 2) << 16, 720 | 52 << 16]
    for number, values in properties:
        words += [number << 8 | 4 * len(values) << 24, *values]
    return words


class Option(unittest.TestCase):
    def build(self, **options):
        return build_mod.build_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), profile="extras", **options)

    def test_it_needs_the_scopes(self):
        with self.assertRaisesRegex(ValueError, "--video-menu needs --scopes: The pages set"):
            self.build(video_menu="on", shutter_count="total")
        with self.assertRaisesRegex(ValueError, "--video-menu needs --scopes"):
            xpan_build.admit_xpan_rom(None, indicator="ding", stop_indicator=None, crop=False, video_menu="on")
        self.assertEqual((vp.admit(None), vp.defines("off"), vp.defines("on")), ("off", [], ["-DR5_VIDEO_MENU=1"]))
        with self.assertRaisesRegex(ValueError, "unknown --video-menu"):
            vp.admit("yes")
        with self.assertRaisesRegex(ValueError, "facts of the page"):
            vp.facts("off")

    def test_with_it_the_shutter_count_has_room(self):
        def hooks(**options):
            return sorted(h["destination"] for h in xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, **options).hooks)
        menu = hooks(scopes="on", video_menu="on")
        self.assertEqual(menu, hooks(scopes="on"))  # the same four windows
        self.assertEqual(hooks(scopes="on", video_menu="on", shutter_count="both"), menu)

    def test_the_guard_pages_hold_canon_s_functions(self):
        contract, _, _ = feature_contract.load_hooks(optional_extensions=(sco.HOOK_EXTENSION, vp.GUARD_EXTENSION), crop=False)
        pages = {int(p, 16) for p in contract["source_guard_pages"]}
        table = canon_names.NAMES["DIALOGS"].number
        self.assertLessEqual({c & ~4095 for c in (*vp.CALLS, *(canon_names.NAMES[n].number for n in (*vp.FRAME_CALLS, *vp.NUMBER_CALLS)), table, table + 4 * 621)}, pages)

    def test_only_firmware_2_2_1(self):
        for firmware in firmware_tables.known():
            self.assertIn("video_menu", firmware.not_yet)

    def test_names_and_paths_are_those_of_the_sources_and_the_guide(self):
        source = (VIDEO_SRC / "video_settings.h").read_text() + (VIDEO_SRC / "video_menu.h").read_text()
        guide = (VIDEO_SRC.parents[3] / "docs" / "usage.md").read_text(encoding="utf-8")
        for path in vp.FILE_PATHS:
            self.assertIn(f'"{path[:-1].decode()}"', source)
            self.assertTrue(path[3:-1].decode() in guide)
        self.assertTrue("--video-menu" in guide)

    def test_the_number_of_the_text_of_an_item_that_is_only_a_text(self):
        """The title and the sentence of the screen with a reason take 0x0B alone; the long number is that of the name of a row."""
        source = (VIDEO_SRC / "video_page.c").read_text()
        self.assertIn("#define PLAIN_TEXT 0x0000000Bu\n", source)
        self.assertIn("#define PLAIN_ROW_NAME 0x010C0B00u\n", source)


class Linked(unittest.TestCase):
    """The image: what tools/video_page.py, and with the shutter count tools/video_menu.py, look at."""
    S = 0x199000

    def image(self, colors=False, markers=False):
        s = self.S
        symbols = {"_resident_start": s, "_resident_data_end": s + 0x2000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000, "_bss_objects_end": 0x1A2000,
                   "root_mod_active": s + 0x410, "live_table": 0x1A1000, "live_dialog_api": s + 0x100, "live_dialog_step": s + 0x200, "live_dialog_write": s + 0x210,
                   "live_table_ready": s + 0x220, "video_page_state": 0x1A0100, "video_settings_state": 0x1A0500, "video_page_api": s + 0x300,
                   "canon_histogram_api": s + 0x1000, "canon_histogram_state": 0x1A0600, "scopes_trace_state": 0x1A0700,
                   "video_number_api": s + 0x1100, "video_number_state": 0x1A0B00, "video_marker_state": 0x1A0C00,
                   "scopes_marks_api": s + 0x1080, "scopes_marks_step": s + 0x20, "scopes_marks_state": 0x1A0A00}
        symbols.update({name: s + 0x500 + 4 * i for i, name in enumerate(vp.SYMBOLS) if name not in symbols})
        data = bytearray(0x2100)
        struct.pack_into(f"<{3 + len(vp.false_color_key.CALLS)}I", data, 0x140, s + 1, s + 3, s + 5, *vp.false_color_key.CALLS)
        struct.pack_into(f"<{4 + len(vp.CALLS)}I", data, 0x340, s + 7, s + 9, s + 11, s + 0x411, *vp.CALLS)
        struct.pack_into("<I", data, 0x1040, canon_names.NAMES["HISTOGRAM_SHOW"].number)
        struct.pack_into("<3I", data, 0x10C0, *(canon_names.NAMES[n].number for n in vp.FRAME_CALLS))
        struct.pack_into("<8I", data, 0x1140, s + 0x15, s + 0x17, *(canon_names.NAMES[n].number for n in vp.NUMBER_CALLS))
        data[0x700:0x700 + 32] = b"".join(vp.FILE_PATHS)
        return data, symbols, {"live_table": 4 * (629 + colors + 8 * markers), **vp.OBJECTS, "video_page_state": 532 + 96 * (5 + colors + 8 * markers) + 16 * markers,
                               "video_marker_state": 180 if markers else 60}

    def verify(self, data, symbols, sizes, left=600_000, **parts):
        return vp.verify_linked(bytes(data), symbols, sizes, vp.facts("on"), minimum_user_left=524_304, remaining_user_bytes=left, **parts)

    def test_each_tool_brings_its_own_pages(self):
        """As in the C files: tests/test_page_room.cpp of the module counts the same pages, and the compiler checks the bytes."""
        for parts in ({}, {"colors": True}, {"markers": True}, {"colors": True, "markers": True}):
            self.verify(*self.image(**parts), **parts)
            for name in ("live_table", "video_page_state", "video_marker_state"):
                data, symbols, sizes = self.image(**parts)
                sizes[name] -= 4
                with self.subTest(name, **parts), self.assertRaisesRegex(ValueError, name + " outside owned BSS"):
                    self.verify(data, symbols, sizes, **parts)

    def test_accepts_the_image_and_refuses_drift(self):
        data, symbols, sizes = self.image()
        self.assertEqual(self.verify(data, symbols, sizes)["kept_in"], ["RMODTOOL.CFG", "RMODTOO2.CFG"])
        for at, message in [(0x140 + 4 * i, "live dialog API") for i in range(11)] + [(0x340 + 4 * i, "video page API") for i in range(4 + len(vp.CALLS))] + [
                (0x700, "names of the files"), (0x712, "names of the files"), (0x1040, "canon_histogram_api"), *((0x10C0 + 4 * i, "scopes_marks_api") for i in range(3)),
                *((0x1140 + 4 * i, "video_number_api") for i in range(8))]:
            bad = bytearray(data)
            bad[at] ^= 1
            with self.subTest(at=hex(at)), self.assertRaisesRegex(ValueError, message):
                self.verify(bad, symbols, sizes)
        for s, z, left, message in (({k: v for k, v in symbols.items() if k != "video_pages"}, sizes, 600_000, "missing"),
                                    (symbols, {**sizes, "video_page_state": 4}, 600_000, "outside owned BSS"),
                                    (symbols, {**sizes, "live_table": 4 * 628}, 600_000, "outside owned BSS"),
                                    ({**symbols, "video_pages": 0x1A0000}, sizes, 600_000, "outside resident"), (symbols, sizes, 1, "heap floor")):
            with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                self.verify(data, s, z, left)

    def test_objects(self):
        good = "".join(f"         U {n}\n" for n in ("video_choice_state", "video_marker_from_file", "video_marker_to_file", "video_marker_use", "canon_x"))
        sco.check_object("video_settings", good, "", page=True)
        for bad, code in ((good + "         U memcpy\n", ""), (good, "movt r0, #1")):
            with self.assertRaises(ValueError):
                sco.check_object("video_settings", bad, code, page=True)
        for markers in (False, True):  # the numbers of the markers are chosen only where there are markers
            sco.check_object("video_marker_numbers", "         U video_settings_state\n" if markers else "", "", page=True, markers=markers)
            with self.assertRaisesRegex(ValueError, "video_settings_state"):
                sco.check_object("video_marker_numbers", "" if markers else "         U video_settings_state\n", "", page=True, markers=markers)

    def test_the_text_hook_goes_on_to_the_shutter_count(self):
        s = self.S
        symbols = {"_resident_start": s, "_resident_load_offset": 0, "video_menu_text_entry": s + 0x100, "video_menu_start_entry": s + 0x180,
                   "video_menu_text": s + 0x200, "video_menu_record": s + 0x220, "shutter_label_entry": s + 0x300}
        data = bytearray(0x800)
        text = vm.text_hook_code(s + 0x100, s + 0x200)[:-8]
        text += vm.thumb_branch(s + 0x100 + len(text), s + 0x301, link=False)
        start = vm.start_hook_code(s + 0x180, s + 0x220)
        at = 0x180 + len(start)
        start += struct.pack("<H", 0x4C00 | 0x1C4 - (at + 4 & ~3) >> 2) + bytes.fromhex("0146")
        start += struct.pack("<2H", 0xF8DF, 0xF000 | 0x1C8 - (0x180 + len(start) + 4 & ~3))
        for at, code in ((0x100, text), (0x180, start), (0x1C4, struct.pack("<2I", 0xE1CFD018, 0xE0A31581))):
            data[at:at + len(code)] = code
        for i, (row, entry) in enumerate(zip(vm.HOOKS, (0x101, 0x181))):
            patch = struct.pack("<3I", row[0], s + entry, row[1]) + bytes.fromhex(row[2])
            data[0x600 + 32 * i:0x600 + 32 * i + len(patch)] = patch
        vm._check_hooks(bytes(data), symbols, True)
        for wrong in ({**symbols, "shutter_label_entry": s + 0x304}, {**symbols, "video_menu_text": s + 0x204}):
            with self.assertRaisesRegex(ValueError, "linked hook differs"):
                vm._check_hooks(bytes(data), wrong, True)
        with self.assertRaisesRegex(ValueError, "linked hook differs"):
            vm._check_hooks(bytes(data), symbols, False)

    def test_one_owner_of_the_window_of_the_menu_s_texts(self):
        menu = [{"va": "0xe0b5d22c", "length": 8, "original_hex": shc.HOOK[2], "destination": "video_menu_text_entry"}]
        own = [{**menu[0], "destination": "shutter_label_entry"}]
        shc.check_hooks(menu, selected=True, crop=False, menu=True)
        with self.assertRaisesRegex(ValueError, "disagrees"):
            shc.check_hooks(menu + own, selected=True, crop=False, menu=True)
        with self.assertRaisesRegex(ValueError, "disagrees"):
            shc.check_hooks(menu, selected=True, crop=False)


if __name__ == "__main__":
    unittest.main()
