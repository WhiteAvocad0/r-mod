# SPDX-License-Identifier: GPL-2.0-or-later
"""The diagrams that the processor makes (tools/counted.py): the options, and what the build checks.

The C files have their tests in src/experimental/video_tools/tests. Host tests only; nothing of Canon's is in here.
"""
import struct
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_scopes import build_mod, firmware_tables, sco, xpan_build  # noqa: E402

import canon_names  # noqa: E402
import counted as cd  # noqa: E402
import quick_row as qr  # noqa: E402

OPTIONS = tuple(cd.FLAGS)


class Option(unittest.TestCase):
    def test_each_needs_the_pages(self):
        for option, flag in cd.FLAGS.items():
            with self.subTest(option):
                with self.assertRaisesRegex(ValueError, f"{flag} needs --video-menu"):
                    build_mod.build_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), profile="extras", scopes="on", **{option: "on"})
                with self.assertRaisesRegex(ValueError, f"{flag} needs --video-menu"):
                    xpan_build.build_xpan_image(rom_path=None, toolchain_dir=Path("t"), output_dir=Path("o"), validate_output_dir=None, manifest_input_key=None,
                                                observer_source_header=None, shutter_worker_source_header=None, crop=False, scopes="on", **{option: "on"})
                with self.assertRaisesRegex(ValueError, f"unknown {flag}"):
                    cd.admit(option, "yes")
                self.assertEqual((cd.admit(option, None), cd.admit(option, "on")), ("off", "on"))

    def test_without_an_option_nothing_is_compiled(self):
        self.assertEqual((cd.selected(), cd.defines(()), cd.c_modules(())), ((), [], ()))
        self.assertEqual(cd.selected(**{option: "off" for option in OPTIONS}), ())
        self.assertEqual(cd.selected(**{option: "on" for option in reversed(OPTIONS)}), OPTIONS)
        for option in OPTIONS:
            self.assertEqual(cd.defines((option,))[0], "-DR5_COUNTED=1")
            self.assertLessEqual({*cd.c_modules((option,))}, {*cd.IMPORTS})
        self.assertEqual({*cd.c_modules(OPTIONS)}, {*cd.IMPORTS})
        self.assertEqual((cd.buttons(()), cd.buttons(OPTIONS)), (0, len(qr.ROW_BYTES) - 1))
        self.assertEqual(cd.buttons(("playback_scopes",)), 0)  # the quick row is for the live view
        self.assertEqual([cd.uses_copy_unit((option,)) for option in OPTIONS], [False, True, True])

    def test_the_check_of_a_dump_knows_each_option(self):
        """A dump with other code of the copy unit is refused by the check already, not only by the build after it."""
        class Asked(Exception):
            pass
        for option in cd.COPY_UNIT:
            with self.subTest(option), mock.patch.object(xpan_build, "admit_xpan_rom", side_effect=Asked) as admit, self.assertRaises(Asked):
                build_mod.check_rom(Path("r"), profile="extras", scopes="on", video_menu="on", **{option: "on"})
            asked = {name: admit.call_args.kwargs.get(name) for name in cd.COPY_UNIT}
            self.assertEqual(asked, {name: "on" if name == option else None for name in cd.COPY_UNIT})

    def test_firmware_1_8_1_and_newer(self):
        for firmware in firmware_tables.known():
            new = firmware_tables.order(firmware.firmware) >= (1, 8, 1)
            self.assertEqual({*OPTIONS} & {*firmware.not_yet}, set() if new else {*OPTIONS}, firmware.title)

    def test_the_record_of_the_build(self):
        for option in OPTIONS:
            facts = cd.facts(option)
            self.assertEqual((facts["choice"], facts["in_the_recording"]), ("on", False))
            self.assertIn("processor", facts["counted_by"])

    def test_the_worker_calls_it_after_the_unit(self):
        text = xpan_build._worker_limitation(False, False, False, False, scopes_on=True, page_on=True, counted=("histogram",))
        self.assertIn("scopes_step, counted_step, video_page_step", text)

    def test_imports(self):
        def listing(names):
            return "".join(f"         U {n}\n" for n in (*names, "canon_x"))
        def names_of(name, options):
            return cd.IMPORTS[name].union(*(more.get(name, set()) for needed, more in cd.MORE_WITH.items() if set(needed) <= {*options}))
        for name in cd.IMPORTS:
            names = names_of(name, OPTIONS)
            cd.check_object(name, listing(names), "", OPTIONS)
            for bad, code in ((listing((*names, "memcpy")), ""), ("", ""), (listing(names), "movt r0, #1")):
                with self.subTest(name), self.assertRaises(ValueError):
                    cd.check_object(name, bad, code, OPTIONS)
        for option in OPTIONS:  # with one option no file has anything of the others
            for name in cd.c_modules((option,)):
                with self.subTest(name, option=option):
                    cd.check_object(name, listing(names_of(name, (option,))), "", (option,))
                    if names_of(name, (option,)) != names_of(name, OPTIONS):
                        with self.assertRaises(ValueError):
                            cd.check_object(name, listing(names_of(name, OPTIONS)), "", (option,))
        for options, place in (((OPTIONS[0],), ()), (("cie_diagram",), ("video_place",)), (("playback_scopes",), ("video_place",))):
            moved = listing((*names_of("counted", options), "scopes_look_place", *place))  # the quick row: a finger moves it
            cd.check_object("counted", moved, "", options)
        button = cd.quick_row_imports("quick_row", OPTIONS)
        self.assertEqual((button, cd.quick_row_imports("quick_row", ("histogram",)), cd.quick_row_imports("quick_keys", OPTIONS)),
                         ({"counted_measure_again", "counted_measure_says", "counted_state"}, frozenset(), frozenset()))
        qr.check_object("quick_row", listing((*qr.IMPORTS["quick_row"], *button)), "", button)
        with self.assertRaises(ValueError):
            qr.check_object("quick_row", listing((*qr.IMPORTS["quick_row"], *button)), "")
        usual = sco.IMPORTS["waveform_layer_driver"]
        sco.check_object("waveform_layer_driver", listing(usual), "", page=True)
        sco.check_object("waveform_layer_driver", listing((*usual, "counted_state")), "", page=True, processor=True)
        with self.assertRaises(ValueError):
            sco.check_object("waveform_layer_driver", listing((*usual, "counted_state")), "", page=True)


class Linked(unittest.TestCase):
    S = 0x199000
    STATES = cd.objects(OPTIONS)

    def image(self):
        s = self.S
        symbols = {"_resident_start": s, "_resident_data_end": s + 0x2000, "_resident_load_offset": 0x40, "_bss_start": 0x1A0000, "_bss_objects_end": 0x1B0000}
        at = 0x1A0000
        for name, size in self.STATES.items():
            symbols[name], at = at, at + size
        symbols.update({name: s + 0x500 + 4 * i for i, name in enumerate(cd.SYMBOLS) if name not in symbols})
        symbols["counted_api"], symbols["picture_lines_api"] = s + 0x300, s + 0x320
        data = bytearray(0x2100)
        struct.pack_into("<I", data, 0x340, s + 7)
        struct.pack_into("<4I", data, 0x360, *(canon_names.NAMES[name].number for name in cd.BINDINGS["picture_lines_api"]))
        return data, symbols

    def verify(self, data, symbols, sizes=STATES, left=600_000, options=OPTIONS):
        return cd.verify_linked(bytes(data), symbols, sizes, options, minimum_user_left=524_304, remaining_user_bytes=left)

    def test_accepts_the_image_and_refuses_drift(self):
        data, symbols = self.image()
        records = self.verify(data, symbols)
        self.assertEqual(tuple(records), OPTIONS)
        self.assertFalse(any(r["hardware_verified"] for r in records.values()))
        for wrong in (self.S + 6, self.S - 1, self.S + 0x2001):
            bad = bytearray(data)
            struct.pack_into("<I", bad, 0x340, wrong)
            with self.assertRaisesRegex(ValueError, "API table"):
                self.verify(bad, symbols)
        for change, sizes, left, message in (({"counted_step": None}, self.STATES, 600_000, "missing"),
                                             ({"picture_lines_state": None}, self.STATES, 600_000, "missing"),
                                             ({}, {**self.STATES, "counted_state": 4}, 600_000, "outside owned BSS"),
                                             ({"counted_step": 0x1A0000}, self.STATES, 600_000, "outside resident"),
                                             ({}, self.STATES, 1, "heap floor")):
            changed = {k: v for k, v in {**symbols, **change}.items() if v is not None}
            with self.subTest(message), self.assertRaisesRegex(ValueError, message):
                self.verify(data, changed, sizes, left)

    def test_canons_functions_are_the_named_ones(self):
        data, symbols = self.image()
        for word in range(4):
            bad = bytearray(data)
            bad[0x360 + 4 * word] ^= 2
            with self.subTest(word), self.assertRaisesRegex(ValueError, "picture_lines_api"):
                self.verify(bad, symbols)

    def test_one_option_alone_asks_for_nothing_of_the_other(self):
        data, symbols = self.image()
        for option in OPTIONS:
            own = {"counted_step", "counted_api", *cd.OBJECTS, *cd.OBJECTS_OF[option], *cd.CODE_OF[option]}
            alone = {n: at for n, at in symbols.items() if n not in cd.SYMBOLS or n in own}
            with self.subTest(option):
                self.assertEqual(tuple(self.verify(data, alone, options=(option,))), (option,))


if __name__ == "__main__":
    unittest.main()
