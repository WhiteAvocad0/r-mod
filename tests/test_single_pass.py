# SPDX-License-Identifier: GPL-2.0-or-later
"""--scopes-fast-modes: the build side of the diagrams in 8K MP4 and in 4K at 100p and 120p. The C files have their tests in src/experimental/video_tools/tests."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_scopes import build_mod, feature_contract, sco, xpan_build  # noqa: E402

import canon_names  # noqa: E402
import contracts  # noqa: E402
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


class Numbers(unittest.TestCase):
    def test_the_c_code_and_the_table_mean_the_same_number(self):
        """With any other number in place of FAST_MODES_KNOWN the C code does nothing of the option."""
        source = (SRC / "single_pass_door_driver.c").read_text(encoding="utf-8")
        self.assertIn(f"#define ALL_NUMBERS_KNOWN {canon_names.NAMES['FAST_MODES_KNOWN'].number:#010x}u".lower(), source.lower())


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
