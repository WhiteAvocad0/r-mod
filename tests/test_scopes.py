# SPDX-License-Identifier: GPL-2.0-or-later
"""--scopes: waveform, RGB parade and vectorscope over the live picture, counted by the waveform unit of the camera.

The option, the admission and the checks on a linked image. No ROM and no compiler for the camera is needed. What the C files do is tested in
src/experimental/video_tools/tests.
"""
import ctypes as C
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

import build as build_mod  # noqa: E402
import canon_names  # noqa: E402
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
import scopes as sco  # noqa: E402
import video_menu as vm  # noqa: E402
import xpan_build  # noqa: E402


U = C.c_uint32


class Plan(C.Structure):
    _fields_ = [("area", U * 8), ("colour", U * 25), ("layer", U * 14)]


class State(C.Structure):
    _fields_ = [(n, U) for n in ("state", "why", "since", "wait", "place", "pictures", "done", "seen", "quiet", "writing", "finishing",
                                 "maps", "shown", "last", "hidden", "opening", "to_stop", "away", "elsewhere", "longest", "left", "tries", "scope", "width", "height", "clip_stop", "closed",
                                 "trouble", "hindered", "log_wait", "row_waits")] + [("row", U * 8), ("seen_row", U * 8), ("plan", Plan)]


class Opening(C.Structure):
    _fields_ = [(n, U) for n in ("wanted", "asked", "given", "refused", "value", "parameters", "answered")]


class Choice(C.Structure):
    _fields_ = [(n, U) for n in ("choice", "ticks", "looked", "loaded", "saved", "seen", "pause", "failed", "fresh", "named_scope", "named_markers")]


class Builder(unittest.TestCase):
    def test_choice_and_defines(self):
        self.assertEqual(sco.admit(None), "off")
        self.assertEqual([sco.defines(c) for c in sco.CHOICES], [[], ["-DR5_SCOPES=1"]])
        with self.assertRaisesRegex(ValueError, "unknown --scopes 'histogram'"):
            sco.admit("histogram")
        with self.assertRaisesRegex(ValueError, "need --scopes"):
            sco.facts("off")
        self.assertIn("Canon hardware", sco.facts("on")["counted_by"])

    def test_only_without_the_crop(self):
        for profile, wavs in (("xpan-crop", {}), ("shutter-feedback", {"startup_wav": Path("a"), "shutter_wav": Path("b")})):
            with self.assertRaisesRegex(ValueError, "--scopes"):
                build_mod.build_image(rom_path=Path("r"), toolchain_dir=Path("t"), output_dir=Path("o"), profile=profile,
                                      scopes="on", **wavs)
        with self.assertRaisesRegex(ValueError, "without the XPan crop"):
            xpan_build.admit_xpan_rom(Path("r"), indicator=None, stop_indicator=None, scopes="on", crop=True)

    def test_not_beside_the_shutter_count(self):
        with self.assertRaisesRegex(ValueError, "--scopes cannot be combined with --shutter-count: Both need the entry Manual/software URL"):
            build_mod.build_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), profile="extras", scopes="on",
                                  shutter_count="total")

    def test_it_can_be_the_only_extra_and_brings_five_hooks(self):
        def admitted(indicator=None, **options):
            got = xpan_build.admit_xpan_rom(None, indicator=indicator, stop_indicator=None, crop=False, **options)
            return [h["destination"] for h in got.hooks], got.rom_provenance["camera_checked_regions"]
        hooks, _ = admitted(scopes="on")
        ours = {"scopes_lists", "scopes_lists_load_entry", "scopes_open_entry", "video_menu_start_entry", "video_menu_text_entry"}
        self.assertEqual(set(hooks), {"export_refresh_precopy", "root_peer_shim", *ours})
        without, regions = admitted(indicator="ding")
        with_, more = admitted(indicator="ding", scopes="on")
        self.assertEqual((set(with_) - set(without), more > regions), (ours, True))

    def test_the_hooks_are_those_of_the_option(self):
        _, hooks, _ = feature_contract.load_hooks(optional_extensions=(sco.HOOK_EXTENSION,), crop=False)
        sco.check_hooks(hooks, selected=True)
        with self.assertRaisesRegex(ValueError, "disagrees"):
            sco.check_hooks(hooks, selected=False)
        for i, hook in enumerate(hooks):
            if hook["destination"].startswith(("scopes_", "video_menu_")):
                with self.assertRaisesRegex(ValueError, "disagrees"):
                    sco.check_hooks(hooks[:i] + hooks[i + 1:], selected=True)
                with self.assertRaisesRegex(ValueError, "disagrees"):
                    sco.check_hooks([*hooks[:i], {**hook, "original_hex": "00" * hook["length"]}, *hooks[i + 1:]], selected=True)

    def test_the_guard_pages_hold_canon_s_functions(self):
        contract, _, _ = feature_contract.load_hooks(optional_extensions=(sco.HOOK_EXTENSION,), crop=False)
        pages = {int(p, 16) for p in contract["source_guard_pages"]}
        # and the pages of the hooks are compared with them
        pages |= {row[0] & ~4095 for row in vm.HOOKS}
        table = canon_names.NAMES["MENU_STARTS"].number
        self.assertTrue({c & ~4095 for c in (*sco.CALLS, *vm.MENU_CALLS, *filter(None, vm.FILE_CALLS), table)} <= pages)

    def test_only_firmware_2_2_1(self):
        for firmware in firmware_tables.known():
            self.assertIn("scopes", firmware.not_yet)
            with self.assertRaisesRegex(ValueError, "waveform unit has not been compared"):
                firmware_tables.Choice(firmware.firmware, {"scopes": "on"})
        choice = firmware_tables.Choice(None, {"scopes": "on"})
        self.assertEqual((bool(choice), choice.record()["starts_on"]), (False, ["2.2.1"]))
        self.assertIn("Left out: 2.2.0 (scopes: Canon's code for the waveform unit", firmware_tables.message(choice.record()))

    def test_no_page_of_canon_s_changes_without_the_lists(self):
        source = (XPAN_SRC / "feature_pages.c").read_text()
        self.assertLess(source.index("if(!scopes_lists_prepare())return 3u;"), source.index("code_patch_apply("))


class LinkedImage(unittest.TestCase):
    START = 0x199000

    def image(self):
        s = self.START
        symbols = {"_resident_start": s, "_resident_data_end": s + 0x2000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000,
                   "_bss_objects_end": 0x1A1000, "scopes_state": 0x1A0100, "scopes_opening": 0x1A0400, "scopes_api": s + 0x100,
                   "root_mod_active": s + 0x410, "scopes_open_entry": s + 0x200, "scopes_lists": s + 0x800, "scopes_may_open": s + 0x500,
                   "scopes_lists_prepare": s + 0x600, "scopes_step": s + 0x700, "scopes_view": s + 0x720, "scopes_plan_make": s + 0x740,
                   "scopes_matrix": s + 0x760, "scopes_lines_draw": s + 0x780, "scopes_list_of_window_2": s + 0x7A0, "scopes_canons_list": s + 0x7C0,
                   "scopes_lists_load_entry": s + 0xD00,
                   "video_menu_text_entry": s + 0x900, "video_menu_start_entry": s + 0x980, "video_menu_text": s + 0xA00,
                   "video_menu_record": s + 0xA20, "video_menu_next_scope": s + 0xA40, "video_choice": s + 0xA60,
                   "video_choice_step": s + 0xA80, "video_menu_api": s + 0xB00, "video_file_api": s + 0xB20, "video_choice_state": 0x1A0500}
        data = bytearray(0x2100)
        struct.pack_into(f"<{8 + len(sco.CALLS)}I", data, 0x140, *(s + n for n in (0x401, 0x403, 0x405, 0x407, 0x409, 0x40B, 0x40D, 0x411)), *sco.CALLS)
        struct.pack_into("<5I", data, 0xB40, s + 0x40D, *vm.MENU_CALLS)
        struct.pack_into("<13I", data, 0xB60, *(call or s + 0x40F for call in vm.FILE_CALLS))
        data[0xC00:0xC00 + 32] = b"".join(vm.FILE_PATHS)
        # Both hooks whole, with the words that they load behind the second one: at 0x9C0, 0x9C4 and 0x9C8
        text, start = vm.text_hook_code(s + 0x900, s + 0xA00), vm.start_hook_code(s + 0x980, s + 0xA20)

        def load_pc(at, word):  # ldr.w pc,[pc,#n]
            return struct.pack("<2H", 0xF8DF, 0xF000 | word - (at + 4 & ~3))
        text += load_pc(0x900 + len(text), 0x9C0)
        at = 0x980 + len(start)
        start += struct.pack("<H", 0x4C00 | 0x9C4 - (at + 4 & ~3) >> 2) + bytes.fromhex("0146")  # ldr r4,[pc,#n]; mov r1,r0
        start += load_pc(0x980 + len(start), 0x9C8)
        self.ends = {"text": 0x940 + len(text) - 4, "start": 0x9C0 + len(start) - 8}
        for at, code in ((0x900, text), (0x980, start), (0x9C0, struct.pack("<3I", 0xE0B5D235, 0xE1CFD018, 0xE0A31581))):
            data[0x40 + at:0x40 + at + len(code)] = code
        for at, code in ((0x240, sco.hook_code(s + 0x200, s + 0x500)), (0xD40, sco.load_hook_code(s + 0xD00, s + 0x7A0))):
            data[at:at + len(code)] = code
        at = 0x1800
        for (va, length, before), destination in ((sco.OPENING, s + 0x201), (sco.LISTS_WORD, s + 0x800),
                                                   (vm.HOOKS[0][:3], s + 0x901), (vm.HOOKS[1][:3], s + 0x981), (sco.LISTS_LOAD, s + 0xD01)):
            patch = struct.pack("<3I", va, destination, length) + bytes.fromhex(before)
            data[at:at + len(patch)] = patch
            at += 28
        return data, symbols, {"scopes_state": sco.STATE_BYTES, "scopes_opening": sco.OPENING_BYTES, "scopes_lists": sco.LISTS_BYTES,
                               "video_choice_state": vm.STATE_BYTES}

    def verify(self, data, symbols, sizes, left=600_000):
        hooks = [{"va": hex(va), "length": n, "original_hex": old, "destination": d}
                 for (va, n, old), d in ((sco.OPENING, sco.HOOK_ENTRY), (sco.LISTS_WORD, sco.LISTS), (sco.LISTS_LOAD, sco.LOAD_ENTRY), *((row[:3], row[3]) for row in vm.HOOKS))]
        return sco.verify_linked(bytes(data), symbols, sizes, sco.facts("on"), hooks, minimum_user_left=524_304,
                                 remaining_user_bytes=left)

    def test_the_states_have_the_sizes_that_the_builder_checks(self):
        self.assertEqual((C.sizeof(State), C.sizeof(Opening), C.sizeof(Choice)), (sco.STATE_BYTES, sco.OPENING_BYTES, vm.STATE_BYTES))

    def test_accepts_the_image_and_says_that_no_camera_has_run_it(self):
        record = self.verify(*self.image())
        self.assertEqual((record["diagrams"], record["hardware_verified"]), (["waveform", "parade", "vectorscope"], False))

    def test_the_hook_keeps_canon_s_three_stores_and_jumps_back_behind_them(self):
        code = sco.hook_code(0x199200, 0x199500)
        old = bytes.fromhex(sco.OPENING[2])
        self.assertIn(old[:6], code)
        self.assertEqual((len(code) % 4, code[-4:]), (0, struct.pack("<I", 0xE09B6261)))

    def test_the_second_hook_keeps_canon_s_four_instructions(self):
        code, old = sco.load_hook_code(0x199D00, 0x1997A0), bytes.fromhex(sco.LISTS_LOAD[2])
        self.assertIn(old[:2], code)  # the first one, then two together, and for the last one the address that it makes: aligned pc + 0x164
        self.assertIn(old[2:6], code)
        self.assertEqual((old[6:], code[-8:]), (bytes.fromhex("59a2"), struct.pack("<2I", (0xE08DED36 + 4 & ~3) + 0x59 * 4, 0xE08DED39)))

    def test_refuses_drift(self):
        data, symbols, sizes = self.image()
        for at, message in [(0x140 + 4 * i, "API table") for i in range(8 + len(sco.CALLS))] + [
                *((0xB40 + 4 * i, "video_menu_api table") for i in range(5)), *((0xB60 + 4 * i, "video_file_api table") for i in range(13)),
                (0xC00, "name of a file"), (0x940, "linked hook differs from its source"), (0x9C6, "linked hook differs from its source"),
                *((self.ends["text"] + i, "end of the linked hook") for i in range(4)), *((self.ends["start"] + i, "end of the linked hook") for i in range(8)),
                *((0xA00 + 4 * i, "end of the linked hook") for i in range(3)), (0x1800 + 2 * 28 + 4, "patch record"),
                (0x1800 + 3 * 28 + 12, "patch record"),
                (0x240, "linked hook"), (0xD40, "linked hook"), (0xD5C, "linked hook"), (0x1800 + 4 * 28, "patch record"),
                (0x25C, "linked hook"), (0x1804, "patch record"), (0x180C, "patch record"), (0x1820, "patch record")]:
            bad = bytearray(data)
            bad[at] ^= 1
            with self.subTest(at=hex(at)), self.assertRaisesRegex(ValueError, message):
                self.verify(bad, symbols, sizes)
        for s, z, left, message in (
            ({k: v for k, v in symbols.items() if k != "scopes_step"}, sizes, 600_000, "symbols missing"),
            (symbols, {**sizes, "scopes_state": 4}, 600_000, "owned BSS"),
            (symbols, {**sizes, "scopes_lists": 840}, 600_000, "memory lists"),
            (symbols, {**sizes, "video_choice_state": 32}, 600_000, "video_choice_state outside owned BSS"),
            ({**symbols, "video_menu_text": 0x1B0000}, sizes, 600_000, "video_menu_text outside resident"),
            ({**symbols, "scopes_view": 0x1B0000}, sizes, 600_000, "outside resident"),
            (symbols, sizes, 1, "heap floor"),
        ):
            with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                self.verify(data, s, z, left)

    def test_refuses_another_register_in_place_of_the_jump_back(self):
        """A short load of r7 from the same word: only one bit of its code differs from that of a load of the jump."""
        for at, word in (("text", 0xA00), ("start", 0xA08)):
            data, symbols, sizes = self.image()
            place = self.ends[at] + (4 if at == "start" else 0)
            struct.pack_into("<2H", data, place, 0x4F00 | (word - 0x40 - (place - 0x40 + 4 & ~3) >> 2), 0xBF00)
            with self.subTest(at), self.assertRaisesRegex(ValueError, "end of the linked hook"):
                self.verify(data, symbols, sizes)

    def test_the_hook_takes_little_of_the_stack_of_canon_s_task(self):
        def usage(question=56, look=40, read=0, active=0, kind="static"):
            line = lambda file, name, size: f"C:\\x\\{file}.c:1:2:{name}\t{size}\t{kind}\n"
            return {"waveform_open_driver": line("waveform_open_driver", "scopes_may_open", question) + line("waveform_open_driver", "all_right", look),
                    "memory_right_driver": line("memory_right_driver", "scopes_lists_prepare", 400),
                    "waveform_driver": line("waveform_driver", "native_read", read) + line("waveform_driver", "native_core", 0),
                    "scopes": line("scopes", "scopes_step", 400),
                    "scopes_view": line("scopes_view", "scopes_pointer_ok", 0),
                    "root_native": line("root_native", "root_mod_active", active)}
        self.assertEqual(sco.check_stack(usage()), 128)
        self.assertEqual(sco.check_stack(usage(look=0, read=8)), 96)
        for more in ({"question": 64}, {"look": 48}, {"read": 8}, {"active": 8}):
            with self.subTest(more), self.assertRaisesRegex(ValueError, "takes 136 bytes of the stack"):
                sco.check_stack(usage(**more))
        with self.assertRaisesRegex(ValueError, "no fixed size"):
            sco.check_stack(usage(kind="dynamic"))
        with self.assertRaisesRegex(ValueError, "no stack size of the question"):
            sco.check_stack({**usage(), "waveform_open_driver": ""})

    def test_object_check(self):
        good = "         U scopes_api\n         U scopes_pointer_ok\n         U video_choice_state\n         U canon_live_units\n"
        sco.check_object("waveform_open_driver", good, "ldr r0, [pc]")
        with self.assertRaisesRegex(ValueError, "unexpected imports: .*memset"):
            sco.check_object("waveform_open_driver", good + "         U memset\n", "")
        with self.assertRaisesRegex(ValueError, "movt"):
            sco.check_object("waveform_open_driver", good, "  movt\tr0, #57471")


if __name__ == "__main__":
    unittest.main()
