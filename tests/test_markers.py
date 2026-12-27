# SPDX-License-Identifier: GPL-2.0-or-later
"""--marker-lines and --marker-frame: framing lines over the live picture.

Host tests of the builder, hook inventory and linked image. The C tests are in src/experimental/video_tools/tests.
"""
import copy
import json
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
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
import markers as mk  # noqa: E402
import record_indicator as ri  # noqa: E402
import screenshot as sc  # noqa: E402
import shutter_count as shc  # noqa: E402
import xpan_build  # noqa: E402

N = {name: canon_names.NAMES[name].number for name in (
    "LIVE_VIEW_PATH", "LIVE_VIEW_MAGNIFY_1", "LIVE_VIEW_MAGNIFY_2", "GUI_SETTINGS", "DRAW_FRAME_REQUEST", "DRAW_FRAME_SHOWN",
    "DRAW_FRAME_CANVAS", "DRAW_FRAME_OBJECTS", "HOOK_DRAW_FRAME", "DRAW_FRAME_CLEAR")}


class Builder(unittest.TestCase):
    def test_size_of_the_two_lists_and_the_workers_memory(self):
        drawing = 12 + 28 * (4 + 20)
        look = 110 + 2 + 24
        self.assertEqual(mk.STATE_BYTES, 4 + 2 * drawing + 38 * 12 + 3 * look + 28 * 10 + 4 * 4)

    def test_choices(self):
        self.assertEqual(mk.admit(None, None), ("off", "off"))
        for bad in (("cross", "off"), ("off", "2.35")):
            with self.assertRaisesRegex(ValueError, "unknown --marker-"):
                mk.admit(*bad)
        self.assertEqual(mk.defines("off", "off"), [])
        self.assertEqual(mk.defines("both", "9:16"), ["-DR5_MARKERS=1", "-DR5_MARKER_LINES=3", "-DR5_MARKER_FRAME=562"])
        with self.assertRaisesRegex(ValueError, "need --marker-lines or --marker-frame"):
            mk.facts("off", "off")

    def test_only_without_the_crop(self):
        for profile, wavs in (("xpan-crop", {}), ("shutter-feedback", {"startup_wav": Path("a"), "shutter_wav": Path("b")})):
            with self.assertRaisesRegex(ValueError, "--marker-lines"):
                build_mod.build_image(rom_path=Path("r"), toolchain_dir=Path("t"), output_dir=Path("o"), profile=profile,
                                      marker_lines="grid", **wavs)
        with self.assertRaisesRegex(ValueError, "without the XPan crop"):
            xpan_build.admit_xpan_rom(Path("r"), indicator=None, stop_indicator=None, marker_frame="1:1", crop=True)

    def test_admission_without_a_dump_has_the_hook_and_its_regions(self):
        def admitted(**options):
            got = xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, **options)
            return [h["destination"] for h in got.hooks], got.rom_provenance["camera_checked_regions"]
        for options in ({"marker_lines": "center"}, {"marker_frame": "4:5"}):
            self.assertEqual(admitted(**options)[0][2:], [mk.HOOK_ENTRY])
        hooks, regions = admitted(shutter_count="total")
        self.assertNotIn(mk.HOOK_ENTRY, hooks)
        self.assertEqual(admitted(shutter_count="total", marker_lines="grid")[1] - regions, 3, "the camera compares three more")

    def test_a_list_that_disagrees_with_the_options_is_refused(self):
        _, hooks, _ = feature_contract.load_hooks(optional_extensions=(mk.HOOK_EXTENSION,), crop=False)
        mk.check_hooks(hooks, selected=True)
        mk.check_hooks(hooks[:2], selected=False)
        changed = copy.deepcopy(hooks)
        changed[-1]["length"] = 8
        for bad, selected in ((hooks, False), (hooks[:2], True), (changed, True), ([*hooks, hooks[-1]], True)):
            with self.assertRaisesRegex(ValueError, "marker hook inventory disagrees"):
                mk.check_hooks(bad, selected=selected)

    def test_every_combination_fits_the_page_tables(self):
        checksums = dict.fromkeys(range(0xE0000000, 0xE4000000, 4096), 1)
        for others in ((), (ri.HOOK_EXTENSION,), (sc.HOOK_EXTENSION,), (ri.HOOK_EXTENSION, sc.HOOK_EXTENSION, *shc.extensions(False))):
            with self.subTest(others=others), tempfile.TemporaryDirectory() as tmp:
                record = feature_contract.generate(Path(tmp), None, crop=False, page_checksums=checksums,
                                                   optional_extensions=(*others, mk.HOOK_EXTENSION))
                self.assertIn(mk.HOOK[0] & ~4095, record["pages"])

    def test_the_names_the_hook_and_the_regions_agree(self):
        names = canon_names.NAMES
        self.assertEqual((names["HOOK_DRAW_FRAME"].number, names["DRAW_FRAME_CLEAR"].number, names["BYTES_DRAW_FRAME"].home),
                         (mk.HOOK[0], mk.CLEAR, mk.HOOK[2]))
        regions = json.loads((ROOT / "config" / "xpan_target_contract.json").read_text())["markers_code_fingerprints"]
        for address, size in ((mk.HOOK[0], mk.HOOK[1]), (mk.CLEAR & ~1, 96)):
            self.assertTrue(any(r["address"] <= address and address + size <= r["address"] + r["bytes"] for r in regions))

    def test_a_firmware_has_all_numbers_of_the_markers_or_says_that_they_are_missing(self):
        for firmware in firmware_tables.known():
            have = {n for n in N if n in firmware.numbers and n != "GUI_SETTINGS"}
            with self.subTest(firmware=firmware.title):
                missing = {"marker_lines", "marker_frame"} & set(firmware.not_yet)
                self.assertIn((len(have), len(missing)), ((0, 2), (len(N) - 1, 0)))
        for options in ({"marker_lines": "grid"}, {"marker_frame": "1:1"}):
            self.assertIn("1.8.1", firmware_tables.Choice(None, options).left_out)
            with self.assertRaisesRegex(ValueError, "AF frames has not been compared"):
                firmware_tables.Choice("1.8.1", options)


class LinkedImage(unittest.TestCase):
    def image(self):
        start = 0x199000
        symbols = {"_resident_start": start, "_resident_data_end": start + 0x1000, "_resident_load_offset": 0x40,
                   "_bss_start": 0x1A0000, "_bss_objects_end": 0x1A1000, "markers_state": 0x1A0100, "markers_api": start + 0x100,
                   "root_mod_active": start + 0x310, mk.HOOK_ENTRY: start + 0x400}
        symbols.update({n: start + 0x200 + 16 * i for i, n in enumerate(("markers_draw", "markers_step", "markers_plan",
                                                                         "markers_check", "markers_choices", "markers_start"))})
        data = bytearray(0x2000)
        entry = symbols[mk.HOOK_ENTRY]
        for at, raw in ((symbols["markers_api"], struct.pack("<3I", start + 0x301, start + 0x305, start + 0x311)),
                        (entry, mk.hook_code(entry, symbols["markers_draw"])),
                        (start + 0x500, struct.pack("<3I", mk.HOOK[0], entry | 1, mk.HOOK[1]) + bytes.fromhex(mk.HOOK[2]))):
            data[0x40 + at - start:0x40 + at - start + len(raw)] = raw
        _, hooks, _ = feature_contract.load_hooks(optional_extensions=(mk.HOOK_EXTENSION,), crop=False)
        return data, symbols, {"markers_state": mk.STATE_BYTES}, hooks

    def verify(self, data, symbols, sizes, hooks, left=600_000):
        return mk.verify_linked(bytes(data), symbols, sizes, mk.facts("both", "2.39"), hooks,
                                minimum_user_left=524_304, remaining_user_bytes=left)

    def test_accepts_the_image_and_says_that_no_camera_has_run_it(self):
        record = self.verify(*self.image())
        self.assertEqual((record["lines"], record["frame"], record["hardware_verified"]), ("both", "2.39", False))

    def test_hook_code_is_the_code_the_compiler_produced(self):
        # From the disassembly of a real build (GNU as 15.2.1), at its linked addresses.
        self.assertEqual(mk.hook_code(0x19CB14, 0x19C762).hex(),
                         "2de96f5004a8fff722febde86f5000221146dff80cc0e0470024dff808f0000095194ae0213149e0")

    def test_refuses_any_changed_byte_of_the_hook(self):
        good, symbols, sizes, hooks = self.image()
        for first, count in ((0x400, 40), (0x500, 22)):
            for i in range(count):
                data = bytearray(good)
                data[0x40 + first + i] ^= 1
                with self.assertRaisesRegex(ValueError, "hook differs|patch record differs"):
                    self.verify(data, symbols, sizes, hooks)

    def test_refuses_drift(self):
        data, symbols, sizes, hooks = self.image()
        bad = bytearray(data)
        struct.pack_into("<I", bad, 0x140, 0xE07F2661)
        for d, s, z, h, left, message in (
            (bad, symbols, sizes, hooks, 600_000, "API table"),
            (data, {**symbols, "root_mod_active": 0x199320}, sizes, hooks, 600_000, "API table"),
            (data, {k: v for k, v in symbols.items() if k != "markers_draw"}, sizes, hooks, 600_000, "symbols missing"),
            (data, symbols, {"markers_state": 4}, hooks, 600_000, "owned BSS"),
            (data, {**symbols, "markers_step": 0x1B0000}, sizes, hooks, 600_000, "outside resident"),
            (data, symbols, sizes, hooks[:2], 600_000, "inventory disagrees"),
            (data, symbols, sizes, hooks, 1, "heap floor"),
        ):
            with self.assertRaisesRegex(ValueError, message):
                self.verify(d, s, z, h, left)

    def test_each_marker_object_has_only_its_own_imports(self):
        imports = {"markers": "markers_plan markers_check markers_choices root_mod_active canon_draw_frame_canvas",
                   "markers_plan": "", "markers_choices": "markers_start"}
        self.assertEqual(set(mk.C_MODULES), set(imports))
        for name, names in imports.items():
            self.assertIn(name + ".c", mk.SOURCE_NAMES)
            good = "".join(f"         U {symbol}\n" for symbol in names.split())
            mk.check_object(name, good, "ldr r0, [pc]")
            for bad in ("memcpy", "memset", "__aeabi_uidiv", "video_choice"):
                with self.assertRaisesRegex(ValueError, "unexpected imports: .*" + bad):
                    mk.check_object(name, good + f"         U {bad}\n", "")
            for op in ("movt", "sdiv", "udiv"):
                with self.assertRaisesRegex(ValueError, op):
                    mk.check_object(name, good, f"  {op}\tr0, r1, r2")
            menu = good + "         U video_choice\n" if name == "markers" else good
            mk.check_object(name, menu, "", menu=True)
            if name == "markers":
                with self.assertRaisesRegex(ValueError, "video_choice"):
                    mk.check_object(name, good, "", menu=True)

    def test_every_function_stays_below_128_bytes_of_stack(self):
        small = "markers_plan.c:1:2:add_box\t48\tstatic\n"
        mk.check_stack("markers_plan", small + "markers_plan.c:3:4:add_users\t120\tstatic\n")
        for bad in ("", "128\tstatic", "136\tstatic", "32\tdynamic"):
            with self.assertRaisesRegex(ValueError, "stack"):
                mk.check_stack("markers_plan", small + "markers_plan.c:3:4:add_users\t" + bad if bad else "")


if __name__ == "__main__":
    unittest.main()
