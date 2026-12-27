# SPDX-License-Identifier: GPL-2.0-or-later
"""--scopes-fast-modes: the build side of the diagrams in 8K MP4 and in 4K at 100p and 120p. The C files have their tests in src/experimental/video_tools/tests."""
import dataclasses
from pathlib import Path
import re
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import test_firmware_tables as invented_image  # noqa: E402
from test_scopes import build_mod, feature_contract, firmware_tables, sco, xpan_build  # noqa: E402

import canon_names  # noqa: E402
import contracts  # noqa: E402
import no_dump  # noqa: E402
import single_pass as sp  # noqa: E402

SRC, INC = xpan_build.VIDEO_SRC_DIR, xpan_build.VIDEO_INC_DIR


class Option(unittest.TestCase):
    def test_it_needs_the_pages(self):
        with self.assertRaisesRegex(ValueError, "--scopes-fast-modes needs --video-menu: The diagrams take"):
            build_mod.build_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), profile="extras", scopes="on", scopes_fast_modes="on")
        with self.assertRaisesRegex(ValueError, "--scopes-fast-modes needs --video-menu"):
            xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, scopes="on", scopes_fast_modes="on")
        self.assertEqual((sp.admit(None), sp.defines("off"), sp.defines("on")), ("off", [], ["-DR5_SINGLE_PASS=1"]))
        with self.assertRaisesRegex(ValueError, "unknown --scopes-fast-modes"):
            sp.admit("yes")
        with self.assertRaisesRegex(ValueError, "facts of the fast modes"):
            sp.facts("off")
        self.assertFalse(sp.facts("on")["in_the_recording"])

    def test_no_hook(self):
        hooks = [xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, crop=False, scopes="on", video_menu="on", scopes_fast_modes=choice).hooks
                 for choice in ("off", "on")]
        self.assertEqual(hooks[0], hooks[1])

    def test_each_page_with_a_name_of_the_option_is_compared(self):
        """Canon's code and data that the files name lie in pages that this option, --scopes or every image of extras compares."""
        contract, _, _ = feature_contract.load_hooks(optional_extensions=(sco.HOOK_EXTENSION, sp.GUARD_EXTENSION), crop=False)
        guards = {int(p, 16) for p in contract["source_guard_pages"]}
        fingerprints = {e["address"] for name in ("extra", "scopes", "scopes_fast_modes") for e in contracts.XPAN_TARGET_CONTRACT[name + "_code_fingerprints"]}
        source = "".join((INC / n if (INC / n).is_file() else SRC / n).read_text(encoding="utf-8") for n in sp.SOURCE_NAMES)
        used = [n for name, n in canon_names.NAMES.items() if n.kind in ("code", "place") and "CANON_" + name in source]
        self.assertGreater(len(used), 25)
        for name in used:
            self.assertIn(name.number & ~4095, fingerprints, name.name)
        own = {e["address"] for e in contracts.XPAN_TARGET_CONTRACT["scopes_fast_modes_code_fingerprints"]}
        self.assertLessEqual(own, guards)

    def test_imports(self):
        lines = lambda *names: "".join(f"         U {n}\n" for n in names)
        for name in sp.C_MODULES:
            allowed = sp.MORE_IMPORTS.get(name, ())
            sp.check_object(name, lines(*allowed, "canon_x"), "")
            with self.subTest(name), self.assertRaisesRegex(ValueError, "unexpected imports: .*memcpy"):
                sp.check_object(name, lines(*allowed, "memcpy"), "")
        sp.check_object("single_pass_run", lines("single_pass_area_ask"), "")
        with self.assertRaisesRegex(ValueError, "unexpected imports"):  # a file of calculation takes nothing
            sp.check_object("single_pass_look", lines("single_pass_area_ask"), "")
        with self.assertRaisesRegex(ValueError, "unexpected imports"):
            sp.check_object("single_pass_diagram", "", "")
        with self.assertRaisesRegex(ValueError, "movt"):
            sp.check_object("single_pass_run", "", " movt r0, #1")

    def test_what_the_files_of_the_diagrams_take_more(self):
        lines = lambda names: "".join(f"         U {n}\n" for n in names)
        for name, more in sp.SCOPE_IMPORTS.items():
            usual = sco.IMPORTS[name] | sco.PAGE_IMPORTS.get(name, set())
            sco.check_object(name, lines(usual), "", page=True)
            sco.check_object(name, lines(usual | more), "", page=True, fast=True)
            for names, fast in ((usual | more, False), (usual, True)):
                with self.subTest(name, fast=fast), self.assertRaisesRegex(ValueError, "unexpected imports"):
                    sco.check_object(name, lines(names), "", page=True, fast=fast)

    def test_the_hook_still_fits_on_the_stack_of_canon_s_task(self):
        def usage(question=48, look=8, own=0, stop=0):
            line = lambda file, *rows: "".join(f"C:\\x\\{file}.c:1:2:{name}\t{size}\tstatic\n" for name, size in rows)
            return {"waveform_open_driver": line("waveform_open_driver", ("scopes_may_open", question), ("all_right", 40)),
                    "waveform_driver": line("waveform_driver", ("native_read", 0), ("native_core", 0)),
                    "scopes_view": line("scopes_view", ("scopes_pointer_ok", 0)), "root_native": line("root_native", ("root_mod_active", 0)),
                    "single_pass_run": line("single_pass_run", ("single_pass_receiver_look", look)),
                    "single_pass_door_driver": line("single_pass_door_driver", ("single_pass_door_is_own_receiver", own), ("single_pass_door_register_read", 0)),
                    "single_pass_diagram": line("single_pass_diagram", ("single_pass_diagram_stop", stop))}
        self.assertEqual(sco.check_stack(usage()), 128)
        for more in ({"question": 56}, {"look": 16}, {"own": 8}, {"stop": 16}):
            with self.subTest(more), self.assertRaisesRegex(ValueError, "takes 136 bytes of the stack"):
                sco.check_stack(usage(**more))


class OtherFirmwares(unittest.TestCase):
    """On a firmware on which one of Canon's numbers for a count is not known, just this option is missing. On 1.8.1 and newer all are known."""
    ON = {"scopes_fast_modes": "on"}
    NUMBERS, PAGES = firmware_tables.part_symbols("scopes_fast_modes")
    SWITCH = "canon_fast_modes_known"
    WITH_IT = [f for f in firmware_tables.known() if firmware_tables.order(f.firmware) >= (1, 8, 1)]

    def test_what_only_this_option_needs(self):
        self.assertLessEqual({self.SWITCH, "canon_reader_start", "canon_area_ask", "canon_live_ring"}, self.NUMBERS)
        self.assertFalse(self.NUMBERS & {"canon_live_trigger", "canon_task_to_core", "canon_sleep_ms", "canon_unit_users"}, "others need these too")
        self.assertFalse(any(canon_names.NAMES[s[6:].upper()].kind == "fixed" for s in self.NUMBERS))
        others = {e["address"] for name, entries in contracts.XPAN_TARGET_CONTRACT.items() if name.endswith("code_fingerprints") and "fast_modes" not in name for e in entries}
        own = [e for e in contracts.XPAN_TARGET_CONTRACT["scopes_fast_modes_code_fingerprints"] if e["address"] not in others]
        self.assertEqual(self.PAGES, {f"canon_code_{e['address']:08x}" for e in own})
        self.assertEqual({e["bytes"] for e in own}, {4096}, "another page can stand in for each")

    def test_the_c_code_and_the_table_mean_the_same_number(self):
        source = (SRC / "single_pass_door_driver.c").read_text(encoding="utf-8")
        self.assertIn(f"#define ALL_NUMBERS_KNOWN {canon_names.NAMES['FAST_MODES_KNOWN'].number:#010x}u".lower(), source.lower())
        for firmware in firmware_tables.known():
            self.assertNotIn("FAST_MODES_KNOWN", firmware.numbers, "the builder says it, no file")

    def test_a_build_goes_on_and_names_them(self):
        others = [v for v in firmware_tables.firmwares() if v != "2.2.1"]
        whole = [f.firmware for f in self.WITH_IT]
        for wanted in (None, *others):
            with self.subTest(wanted):
                choice = firmware_tables.Choice(wanted, self.ON)
                record = choice.record()
                self.assertEqual((record["left_out"], record["starts_on"]), ({}, ["2.2.1", *([wanted] if wanted else others)]))
                if wanted in whole:
                    self.assertNotIn("without", record)
                    continue
                versions = [wanted] if wanted else [v for v in others if v not in whole]
                self.assertEqual(list(record["without"]["scopes_fast_modes"]), versions)
                text = firmware_tables.message(record)
                self.assertIn(f"On firmware {', '.join(versions)} it works without the diagrams in 8K MP4 and in 4K at 100p and 120p (Canon's code", text)
                self.assertIn("Everything else of it is there too.", text)
        for options in ({}, {"scopes_fast_modes": "off"}, {"scopes_fast_modes": None}):
            self.assertNotIn("without", firmware_tables.Choice(None, options).record())
        self.assertNotIn("without", firmware_tables.Choice("2.2.1", self.ON).record())

    def numbers_there(self, firmware, used):
        choice = firmware_tables.Choice(None, self.ON, [firmware])
        values = firmware_tables.numbers(firmware.numbers, firmware.code)
        return choice, values, choice.part_numbers(firmware, values, used)

    def test_what_stands_in_place_of_the_missing_numbers(self):
        used = [*self.NUMBERS, *self.PAGES, *(p.replace("_code_", "_sum_") for p in self.PAGES), "canon_of_another_option"]
        for firmware in firmware_tables.known():
            if firmware in self.WITH_IT:
                continue
            with self.subTest(firmware.title):
                _, values, given = self.numbers_there(firmware, used)
                self.assertEqual(given.pop(self.SWITCH), 0)
                self.assertEqual({s: 0 for s in self.NUMBERS - {self.SWITCH} if s not in values}, {s: v for s, v in given.items() if s in self.NUMBERS})
                self.assertNotIn("canon_of_another_option", given, "without this the firmware is left out as a whole")
                for page in self.PAGES - set(values):  # a page of this firmware with its own checksum, so that the start finds it right
                    self.assertIn((given[page], given[page.replace("_code_", "_sum_")]), firmware.code.values())

    def test_1_8_1_and_newer_have_everything(self):
        self.assertEqual({f.firmware for f in self.WITH_IT}, {"2.2.0", "2.1.0", "2.0.0", "1.9.0", "1.8.1"})
        used = [*self.NUMBERS, *self.PAGES, *(p.replace("_code_", "_sum_") for p in self.PAGES)]
        for firmware in self.WITH_IT:
            with self.subTest(firmware.title):
                choice, values, given = self.numbers_there(firmware, used)
                self.assertEqual(given, {self.SWITCH: canon_names.NAMES["FAST_MODES_KNOWN"].number}, "nothing has to stand in for a number")
                self.assertNotIn("without", choice.record())
                self.assertFalse([p for p in self.PAGES if not values[p.replace("_code_", "_sum_")]], "a checksum that nobody made")
                self.assertNotIn(0, firmware.more_code["diagrams in 8K MP4 and 4K 100p/120p"].values())

    def test_the_last_part_of_the_borrowed_memory_is_that_of_each_firmware(self):
        """So small a number that the build does not notice when it has no name. Of Canon's parts one less comes before it on 2.1.0 and older."""
        self.assertEqual(canon_names.NAMES["MEMORY_AREA_LAST_REGION"].number, 224)
        self.assertEqual({f.firmware: int(f.numbers["MEMORY_AREA_LAST_REGION"], 16) for f in self.WITH_IT},
                         {"2.2.0": 224, "2.1.0": 223, "2.0.0": 223, "1.9.0": 223, "1.8.1": 223})
        self.assertIn("56u, CANON_MEMORY_AREA_LAST_REGION}", (INC / "single_pass_canon.h").read_text(encoding="utf-8"))

    def test_canon_s_code_and_data_of_a_count_are_compared_on_each_firmware(self):
        """By the regions of an image with just the options that this one needs."""
        extras = ("scopes", "video_menu", "scopes_fast_modes")
        regions = no_dump.regions(contracts.TARGET_CONTRACT, contracts.XPAN_TARGET_CONTRACT, extras)
        source = "".join(p.read_text(encoding="utf-8") for folder in (SRC, INC) for p in folder.glob("single_pass*"))
        names = sorted(n.name for n in canon_names.NAMES.values() if n.kind in ("code", "place") and re.search(rf"\bCANON_{n.name}\b", source))
        self.assertGreater(len(names), 25)
        for f in self.WITH_IT:
            choice = firmware_tables.Choice(f.firmware, self.ON, [f])
            choice.compares(regions, no_dump.groups(extras))
            places = [(f.code[no_dump.key(r)][0], r["bytes"]) for r in regions]
            places += [(address, firmware_tables.PAGE) for address, _ in choice.more_code[f.title]]
            with self.subTest(f.title):
                self.assertEqual([n for n in names if not any(a <= int(f.numbers[n], 16) & ~1 < a + size for a, size in places)], [])

    def test_a_firmware_with_all_numbers_and_one_that_lacks_a_number(self):
        whole = dataclasses.replace(firmware_tables.known()[0], not_yet={})
        whole.numbers.update({n.name: n.home for n in canon_names.NAMES.values() if n.symbol in self.NUMBERS - {self.SWITCH}})
        used = sorted(self.NUMBERS)
        choice, _, given = self.numbers_there(whole, used)
        self.assertEqual(given, {self.SWITCH: canon_names.NAMES["FAST_MODES_KNOWN"].number})
        self.assertNotIn("without", choice.record())
        less = dataclasses.replace(whole, numbers={n: v for n, v in whole.numbers.items() if n != "READER_START"})
        choice, _, given = self.numbers_there(less, used)
        self.assertEqual(given, {self.SWITCH: 0, "canon_reader_start": 0})
        self.assertIn("(no number yet for canon_reader_start)", firmware_tables.message(choice.record()))

    def test_one_image_for_both_decides_at_the_start(self):
        """The whole way: the tables behind an invented image, and the start code of the camera on an invented firmware with the numbers and one without."""
        camera = invented_image.InTheCamera("test_a_firmware_with_the_same_numbers")
        camera.setUpClass()
        self.addCleanup(camera.doClassCleanups)
        switch = canon_names.NAMES["FAST_MODES_KNOWN"].number
        names = {n: canon_names.NAMES[n].home for n in firmware_tables.IN_FIRMWARE_JSON.values() if n != "FIRMWARE_SUM"}
        reader = {"READER_START": "0xE07F1235"}
        page = {(0xE0100000, 4096): (0xE0100000, 0x12345678)}
        where = {8: self.SWITCH, 12: "canon_reader_start", 16: "canon_code_e03be000", 20: "canon_sum_e03be000"}
        for more, here, wanted in (({**reader}, {**page, (0xE03BE000, 4096): (0xE03BD000, 0x55)}, (switch, 0xE07F1235, 0xE03BD000, 0x55)),
                                   ({}, page, (0, 0, 0xE0100000, 0x12345678))):
            firmware = invented_image.invented(code=here)
            firmware.numbers.update({**names, **more})
            home = firmware_tables.home_numbers()
            raw = bytearray(invented_image.RAW)
            for place, name in where.items():
                struct.pack_into("<I", raw, place, home[name])
            raw = bytes(raw)
            choice = firmware_tables.Choice(None, self.ON, [firmware])

            def run(tool, *argv):
                if tool == "readelf":
                    return "".join(f"{0x800000 + place:08x}  00000102 R_ARM_ABS32  {home[name]:08x} {name}\n" for place, name in where.items())
                if tool == "objcopy":  # the linker's own image for this firmware
                    names_file = Path(argv[-1]).with_name(f"{firmware.firmware}-{firmware.boot_loader}.elf-names.ld")
                    linked = dict(line.rstrip(";").split(" = ") for line in names_file.read_text().splitlines())
                    out = bytearray(raw)
                    for place, name in where.items():
                        struct.pack_into("<I", out, place, int(linked[name], 16))
                    Path(argv[-1]).write_bytes(out)
                return ""

            with self.subTest(wanted=wanted[0]), tempfile.TemporaryDirectory() as folder, mock.patch.object(firmware_tables, "validate_layout"):
                data = firmware_tables.attach(run, Path(folder), [], "", raw, invented_image.Attach.SYMBOLS, choice, contracts.MANIFEST, [], {})
                cause, after = camera.start(data)
                self.assertEqual((cause, struct.unpack_from("<4I", after, 8)), (invented_image.STARTS, wanted))
                self.assertEqual(struct.unpack_from("<4I", camera.start(data, invented_image.HOME_ROM)[1], 8), tuple(home[n] for n in where.values()), "2.2.1 keeps its own")
                self.assertEqual("without" in choice.record(), not wanted[0])


class Linked(unittest.TestCase):
    S = 0x199000

    def image(self):
        s = self.S
        symbols = {"_resident_start": s, "_resident_data_end": s + 0x2000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000, "_bss_objects_end": 0x1A4000,
                   "single_pass_api": s + 0x300, "single_pass_diagram_state": 0x1A0010}
        symbols.update({name: s + 0x500 + 4 * i for i, name in enumerate(sp.SYMBOLS) if name not in symbols})
        table = {**{n: s + 0x801 + 8 * n for n in sp.OWN_CALLS}, **{n: canon_names.NAMES[name].number for n, name in sp.CALLS.items()}}
        self.assertEqual(sorted(table), list(range(len(table))))
        data = bytearray(0x2100)
        struct.pack_into(f"<{len(table)}I", data, 0x340, *(table[n] for n in range(len(table))))
        return data, symbols, len(table)

    def verify(self, data, symbols, sizes=sp.OBJECTS, left=600_000):
        return sp.verify_linked(bytes(data), symbols, sizes, sp.facts("on"), minimum_user_left=524_304, remaining_user_bytes=left)

    def test_the_table_has_the_order_of_the_header(self):
        header = (INC / "single_pass_canon.h").read_text(encoding="utf-8")
        body = header.split("struct single_pass_api {", 1)[1].split("\n};", 1)[0]
        self.assertEqual(body.count("(*"), len(sp.OWN_CALLS) + len(sp.CALLS) + body.count("(*granted)") + body.count("(*returned)") + body.count("(*receiver)"))

    def test_accepts_the_image_and_refuses_drift(self):
        data, symbols, calls = self.image()
        self.assertFalse(self.verify(data, symbols)["hardware_verified"])
        for n in range(calls):
            bad = bytearray(data)
            bad[0x340 + 4 * n] ^= 1
            with self.subTest(call=n), self.assertRaisesRegex(ValueError, "API table"):
                self.verify(bad, symbols)
        for change, sizes, left, message in (({"single_pass_once": None}, sp.OBJECTS, 600_000, "missing"),
                                             ({}, {"single_pass_diagram_state": 4}, 600_000, "outside owned BSS"),
                                             ({"single_pass_check": 0x1A0000}, sp.OBJECTS, 600_000, "outside resident"), ({}, sp.OBJECTS, 1, "heap floor")):
            changed = {k: v for k, v in {**symbols, **change}.items() if v is not None}
            with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                self.verify(data, changed, sizes, left)


if __name__ == "__main__":
    unittest.main()
