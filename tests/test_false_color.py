# SPDX-License-Identifier: GPL-2.0-or-later
"""--false-color: exposure colours over the live picture, painted by the level unit of the display.

The option, the admission and the checks on a linked image. No ROM and no compiler for the camera is needed. What the C files do is tested in
src/experimental/video_tools/tests.
"""
import ctypes as C
from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
XPAN_SRC = ROOT / "src" / "experimental" / "xpan"
VIDEO_SRC = ROOT / "src" / "experimental" / "video_tools" / "src"
for _path in (ROOT / "tools", XPAN_SRC / "tools", VIDEO_SRC.parent / "tools", ROOT / "tests"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import build as build_mod  # noqa: E402
import canon_names  # noqa: E402
import false_color as fc  # noqa: E402
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
import record_indicator as ri  # noqa: E402
import shutter_count as shc  # noqa: E402
import xpan_build  # noqa: E402

N = {name: canon_names.NAMES[name].number for name in (
    "ERROR_NUMBER", "DISPLAY_DEVICE", "GUI_MODE", "GUI_SETTINGS", "DVCTRL", "HIGHLIGHT_ALERT", "PICTURE_ON_DISPLAY",
    "LEVEL_UNIT", "LEVEL_UNIT_RANGES", "DISPLAY_BLOCK", "LEVEL_UNIT_SET_RANGE", "LEVEL_UNIT_SET_COLOUR", "LEVEL_UNIT_RANGE_ON")}


class Range(C.Structure):
    _fields_ = [("start", C.c_uint16), ("end", C.c_uint16)]


class State(C.Structure):
    _fields_ = [("used", C.c_uint32 * 2), ("complete", C.c_uint32 * 2)] + [(n, C.c_uint32) for n in ("refused", "wait", "alert_word", "alert_still")] + [
        ("range", Range * 6)]


class Builder(unittest.TestCase):
    def test_choice_and_defines(self):
        self.assertEqual(fc.admit(None), "off")
        with self.assertRaisesRegex(ValueError, "unknown --false-color 'evf'"):
            fc.admit("evf")
        self.assertEqual([fc.defines(c) for c in fc.CHOICES],
                         [[], ["-DR5_FALSE_COLOR=1"], ["-DR5_FALSE_COLOR=2"], ["-DR5_FALSE_COLOR=3"]])
        with self.assertRaisesRegex(ValueError, "need --false-color"):
            fc.facts("off")
        self.assertIn("Canon hardware", fc.facts("lcd")["painted_by"])

    def test_only_without_the_crop(self):
        for profile, wavs in (("xpan-crop", {}), ("shutter-feedback", {"startup_wav": Path("a"), "shutter_wav": Path("b")})):
            with self.assertRaisesRegex(ValueError, "--false-color"):
                build_mod.build_image(rom_path=Path("r"), toolchain_dir=Path("t"), output_dir=Path("o"), profile=profile,
                                      false_color="lcd", **wavs)
        with self.assertRaisesRegex(ValueError, "without the XPan crop"):
            xpan_build.admit_xpan_rom(Path("r"), indicator=None, stop_indicator=None, false_color="lcd", crop=True)

    def test_it_can_be_the_only_extra_and_brings_no_hook(self):
        def admitted(**options):
            got = xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, **options)
            return [h["destination"] for h in got.hooks], got.rom_provenance["camera_checked_regions"]
        hooks, _ = admitted(false_color="both")
        self.assertEqual(hooks, ["root_peer_shim", "export_refresh_precopy"])
        with_count, regions = admitted(shutter_count="total")
        self.assertEqual(admitted(shutter_count="total", false_color="vf"), (with_count, regions + 5))

    def test_generate_takes_it_alone_but_not_the_guard_pages_of_another_extra(self):
        checksums = dict.fromkeys(range(0xE0000000, 0xE4000000, 4096), 1)
        for extensions, good in (((fc.GUARD_EXTENSION,), True), ((shc.GUARD_EXTENSION,), False), ((), False),
                                 ((ri.HOOK_EXTENSION, fc.GUARD_EXTENSION), True)):
            with self.subTest(extensions=extensions), tempfile.TemporaryDirectory() as tmp:
                make = lambda: feature_contract.generate(Path(tmp), None, crop=False, page_checksums=checksums,
                                                         optional_extensions=extensions)
                if good:
                    self.assertIn("0xe01f4000", make()["source_guard_pages"])
                else:
                    with self.assertRaisesRegex(ValueError, "needs an optional hook extension"):
                        make()

    def test_the_guard_pages_hold_canon_s_functions(self):
        _, _, facts = feature_contract.load_hooks(optional_extensions=(fc.GUARD_EXTENSION,), crop=False)
        contract, _, _ = feature_contract.load_hooks(optional_extensions=(fc.GUARD_EXTENSION,), crop=False)
        pages = {int(p, 16) for p in contract["source_guard_pages"]}
        self.assertEqual(fc.CALLS, tuple(N[n] for n in ("LEVEL_UNIT_SET_RANGE", "LEVEL_UNIT_SET_COLOUR", "LEVEL_UNIT_RANGE_ON")))
        self.assertTrue({c & ~4095 for c in fc.CALLS} <= pages)

    def test_a_firmware_has_all_numbers_or_says_that_they_are_missing(self):
        new = {"ERROR_NUMBER", "DISPLAY_DEVICE", "HIGHLIGHT_ALERT", "LEVEL_UNIT_SET_RANGE", "LEVEL_UNIT_SET_COLOUR", "LEVEL_UNIT_RANGE_ON"}
        for firmware in firmware_tables.known():
            with self.subTest(firmware=firmware.title):
                self.assertEqual(len(new & set(firmware.numbers)), 0 if "false_color" in firmware.not_yet else len(new))
        self.assertIn("1.8.1", firmware_tables.Choice(None, {"false_color": "lcd"}).left_out)
        with self.assertRaisesRegex(ValueError, "level ranges of the display has not been compared"):
            firmware_tables.Choice("1.8.1", {"false_color": "lcd"})


class LinkedImage(unittest.TestCase):
    def image(self):
        start = 0x199000
        symbols = {"_resident_start": start, "_resident_data_end": start + 0x1000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000,
                   "_bss_objects_end": 0x1A1000, "false_color_state": 0x1A0100, "false_color_api": start + 0x100,
                   "false_color_step": start + 0x200, "false_color_levels": start + 0x300, "root_mod_active": start + 0x410}
        data = bytearray(0x2000)
        struct.pack_into("<8I", data, 0x140, start + 0x401, start + 0x403, start + 0x405, start + 0x407, start + 0x411, *fc.CALLS)
        return data, symbols, {"false_color_state": fc.STATE_BYTES}

    def verify(self, data, symbols, sizes, left=600_000):
        return fc.verify_linked(bytes(data), symbols, sizes, fc.facts("both"), minimum_user_left=524_304, remaining_user_bytes=left)

    def test_the_state_has_the_size_that_the_builder_checks(self):
        self.assertEqual(C.sizeof(State), fc.STATE_BYTES)

    def test_accepts_the_image_and_says_that_no_camera_has_run_it(self):
        record = self.verify(*self.image())
        self.assertEqual((record["displays"], record["hardware_verified"]), ("both", False))

    def test_refuses_drift(self):
        data, symbols, sizes = self.image()
        for i in range(8):
            bad = bytearray(data)
            bad[0x140 + 4 * i] ^= 0x10 if i > 3 else 1
            with self.assertRaisesRegex(ValueError, "API table"):
                self.verify(bad, symbols, sizes)
        for s, z, left, message in (
            ({k: v for k, v in symbols.items() if k != "false_color_step"}, sizes, 600_000, "symbols missing"),
            (symbols, {"false_color_state": 4}, 600_000, "owned BSS"),
            ({**symbols, "false_color_step": 0x1B0000}, sizes, 600_000, "outside resident"),
            (symbols, sizes, 1, "heap floor"),
        ):
            with self.assertRaisesRegex(ValueError, message):
                self.verify(data, s, z, left)

    def test_object_check(self):
        good = "         U root_mod_active\n         U canon_level_unit\n"
        fc.check_object("level_ranges_driver", good, "ldr r0, [pc]")
        with self.assertRaisesRegex(ValueError, "unexpected imports: .*memset"):
            fc.check_object("level_ranges_driver", good + "         U memset\n", "")
        with self.assertRaisesRegex(ValueError, "movt"):
            fc.check_object("level_ranges_driver", good, "  movt\tr0, #57471")
        for page in (False, True):  # with the menu both are chosen there
            good = "".join(f"         U {n}\n" for n in (fc.PAGE_IMPORTS if page else fc.IMPORTS)["false_color"])
            fc.check_object("false_color", good, "", page=page)
            with self.assertRaisesRegex(ValueError, "unexpected imports: false_color_levels, false_color_levels_chosen, video_setting_is"):
                fc.check_object("false_color", good, "", page=not page)


if __name__ == "__main__":
    unittest.main()
