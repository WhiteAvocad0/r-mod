"""--calm-edges: calmer edges in movies, a choice of its own beside Canon's Off, On and Enhanced of Digital IS. The build side: the options, the
hooks, the admission and the checks on a linked image.

What the C files do is tested in src/experimental/is_calm_edges/tests. load_tests() below brings those tests into every run of this file."""
import copy
import json
from pathlib import Path
import struct
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
MODULE = ROOT / "src" / "experimental" / "is_calm_edges"
for _path in (ROOT / "tools", ROOT / "src" / "experimental" / "xpan" / "tools", MODULE / "tools", MODULE / "tests"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import build as build_mod  # noqa: E402
import calm_edges as ce  # noqa: E402
import canon_names  # noqa: E402
import contracts  # noqa: E402
import feature_contract  # noqa: E402
import firmware_tables  # noqa: E402
import no_dump  # noqa: E402
import xpan_build  # noqa: E402

HOOK_LIST = json.loads((MODULE / "tools" / "calm-edges-hooks.json").read_text())
PAGES = 58  # without the three that another feature of these images has too


def load_tests(loader, tests, _pattern):
    """The tests of the C files lie beside their code, and "discover -s tests" would not find them there."""
    tests.addTests(loader.loadTestsFromNames(["test_calm_edges_code", "test_calm_edges_choice", "test_calm_edges_dials"]))
    return tests


class BuilderTests(unittest.TestCase):
    def hooks(self):
        return feature_contract.load_hooks(optional_extensions=(ce.HOOK_EXTENSION,), crop=False)

    def test_choices(self):
        self.assertEqual([ce.admit_choice(c) for c in (None, "off", "on", "log")], ["off", "off", "on", "log"])
        with self.assertRaisesRegex(ValueError, "--calm-edges"):
            ce.admit_choice("both")
        with self.assertRaisesRegex(ValueError, "on or log"):
            ce.facts("off")
        self.assertIsNone(ce.facts("on")["writes_files"])
        self.assertFalse(ce.facts("on")["clips_take_turns"])
        self.assertNotIn("calm_edges_log", ce.c_modules("on"))
        self.assertIn("calm_edges_log", ce.c_modules("log"))
        self.assertTrue(all(path.is_file() for path in ce.INPUTS))
        self.assertEqual((ce.c_modules("off"), ce.c_sources("off")), ((), []))

    def test_the_hooks_are_the_ones_of_the_sources(self):
        contract, hooks, _ = self.hooks()
        ce.check_hooks(hooks, selected=True)
        self.assertEqual(len(hooks), 2 + len(ce.HOOKS) + len(ce.CHOICE_HOOKS))
        with self.assertRaisesRegex(ValueError, "--calm-edges"):
            ce.check_hooks(hooks, selected=False)
        with self.assertRaisesRegex(ValueError, "--calm-edges"):
            ce.check_hooks(hooks[:-1], selected=True)
        numbers = {h["va"]: canon_names.named(h["va"]).name for h in HOOK_LIST["hooks"]}
        source = (MODULE / "src" / "calm_edges_hooks.S").read_text()
        for hook in HOOK_LIST["hooks"]:
            self.assertEqual(hook["resume_thumb"], hook["va"] + hook["length"] + 1)
            entry, behind = hook["destination_symbol"], f"ldr pc,=(CANON_{numbers[hook['va']]} + {hook['length'] + 1})"
            if entry in ce.WHOLE:
                self.assertNotIn(entry, source)
            elif entry in ce.GOES_ON:
                self.assertIn(f".global {entry}\n", source)
                self.assertIn("ldr pc,=CANON_VALUE_READ " if entry == "ce_value_entry" else behind, source)
            else:
                self.assertIn(behind, source)
                self.assertIn(f".global {entry.replace('_entry', '_original')}\n", source)
        self.assertEqual(ce.GOES_ON, {"ce_value_entry": canon_names.NAMES["VALUE_READ"].number, "ce_value_set_entry": canon_names.NAMES["HOOK_VALUE_SET"].number + 11})
        self.assertEqual([(h["va"], h["length"], h["original_bytes"], h["destination_symbol"]) for h in HOOK_LIST["hooks"]], [*ce.HOOKS, *ce.CHOICE_HOOKS])

    def test_admission_with_and_without_the_option(self):
        contract, hooks, _ = self.hooks()
        pages = [int(v, 16) for v in contract["source_guard_pages"]]
        contracts.validate_xpan_target_contract_consistency(hooks=hooks, calm_edges=True, guard_pages=pages)
        with self.assertRaises(ValueError):
            contracts.validate_xpan_target_contract_consistency(hooks=hooks, guard_pages=pages)
        for calm, names in ((None, 0), ("on", PAGES), ("log", PAGES)):
            admitted = xpan_build.admit_xpan_rom(None, indicator="ding", stop_indicator=None, calm_edges=calm, crop=False)
            found = [e for e in no_dump.regions(xpan_contract=contracts.XPAN_TARGET_CONTRACT, extras=("calm_edges",) if calm else ())
                     if e["name"].startswith("calm_edges_page_")]
            self.assertEqual(len(found), names)
            self.assertEqual(any(h["destination"] == "calm_edges_words_entry" for h in admitted.hooks), bool(calm))
        with self.assertRaisesRegex(ValueError, "without the XPan crop"):
            xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None, calm_edges="on")

    def test_only_on_2_2_1(self):
        for firmware in firmware_tables.known():
            self.assertIn("2.2.1", firmware.not_yet["calm_edges"])
        with self.assertRaisesRegex(ValueError, "2.2.1"):
            firmware_tables.Choice("2.2.0", {"calm_edges": "on"})
        self.assertEqual(firmware_tables.Choice(None, {"calm_edges": "on"}).record()["starts_on"], ["2.2.1"])
        self.assertFalse(build_mod.api_selection_error("extras", startup_wav=None, shutter_wav=None, options={"calm_edges": "log"}))

    def test_the_stack_of_canons_task(self):
        usage = "a.c:1:2:calm_edges_words_receive\t24\tstatic\na.c:9:2:calm_edges_angle_receive\t16\tstatic\nb.c:1:1:deep\t{}\tstatic"
        code = ("00000000 <calm_edges_words_receive>:\n   0:\tf7ff fffe \tbl\t0 <deep>\n\t\t\t0: R_ARM_THM_CALL\tdeep\n"
                "00000010 <calm_edges_angle_receive>:\n  10:\t4770 \tbx\tlr\n00000000 <deep>:\n   0:\t4770\tbx\tlr\n")
        self.assertEqual(ce.check_stack(usage.format(200), code), {"calm_edges_angle_receive": 48, "calm_edges_words_receive": 256})
        with self.assertRaisesRegex(ValueError, "at most 280"):
            ce.check_stack(usage.format(232), code)
        for jump in ("b.n\t0 <deep>", "b.w\t0 <deep>", "bne.n\t0 <deep>", "bl\t0 <deep>"):  # the last thing a function does may be a jump
            short = code.replace("bl\t0 <deep>\n\t\t\t0: R_ARM_THM_CALL\tdeep", jump)
            self.assertEqual(ce.check_stack(usage.format(200), short)["calm_edges_words_receive"], 256, jump)
        self.assertEqual(ce.check_stack(usage.format(200) + "\nb.c:3:1:more\t16\tstatic", code.replace("<deep>:\n   0:\t4770\tbx\tlr", "<deep.isra.0>:\n   0:\te7fe\tb.n\t20 <more.part.0>"))
                         ["calm_edges_words_receive"], 272)
        with self.assertRaisesRegex(ValueError, "not known"):
            ce.check_stack(usage.format(8), code.replace("CALL\tdeep", "CALL\tunknown"))
        with self.assertRaisesRegex(ValueError, "no fixed size"):
            ce.check_stack(usage.format(8).replace("24\tstatic", "24\tdynamic"), code)

    def test_the_stack_of_canons_menu(self):
        """Canon's own function behind a hook counts nothing: Canon always called it. A call through a pointer goes to Canon too."""
        usage = "\n".join(f"a.c:1:1:{name}\t{8 * n}\tstatic" for n, name in enumerate(ce.CHOICE_ENTRIES)) + "\na.c:1:1:deep\t{}\tstatic"
        code = "".join(f"00000000 <{name}>:\n   0:\tf7ff fffe \tbl\t0 <deep>\n   4:\t4798 \tblx\tr3\n" for name in ce.CHOICE_ENTRIES)
        code += "00000000 <deep>:\n   0:\tf7ff fffe \tbl\t0 <ce_quick_pick_original>\n\t\t\t0: R_ARM_THM_CALL\tce_quick_pick_original\n"
        self.assertEqual(ce.check_choice_stack(usage.format(150), code), 8 * (len(ce.CHOICE_ENTRIES) - 1) + 150)
        with self.assertRaisesRegex(ValueError, "at most 300"):
            ce.check_choice_stack(usage.format(240), code)

    def image(self):
        symbols = {name: 0x199500 + 4 * n for n, name in enumerate((*ce.SYMBOLS, *ce.LOG_SYMBOLS))}
        symbols |= {"_resident_load_offset": 0x100, "_resident_start": 0x199400}
        data = bytearray(0xC00)
        for n, (va, length, original, entry) in enumerate((*ce.HOOKS, *ce.CHOICE_HOOKS)):
            symbols[entry] = 0x199600 + 0x40 * n
            symbols[entry.replace("_entry", "_original")] = symbols[entry] + 12
            at = symbols[entry] - 0x199300
            data[at:at + 16] = bytes.fromhex("2de93f50" "00f000f8" "bde83f50" "f8b50000")
            struct.pack_into("<I", data, at + 24, ce.GOES_ON.get(entry, va + length | 1))
            struct.pack_into("<3I", data, 0x700 + 0x40 * n, va, symbols[entry] | 1, length)
            data[0x70C + 0x40 * n:0x70C + 0x40 * n + length] = bytes.fromhex(original)
        return data, symbols

    def verify(self, data, symbols, choice="log", left=10):
        return ce.verify_linked(bytes(data), symbols, ce.facts(choice), self.hooks()[1], minimum_user_left=5, remaining_user_bytes=left)

    def test_the_linked_image(self):
        data, symbols = self.image()
        self.assertFalse(self.verify(data, symbols)["hardware_verified"])
        plain = {name: at for name, at in symbols.items() if name not in ce.LOG_SYMBOLS}
        self.verify(data, plain, choice="on")
        with self.assertRaisesRegex(ValueError, "the log is in an image"):
            self.verify(data, symbols, choice="on")
        with self.assertRaisesRegex(ValueError, "missing"):
            self.verify(data, plain)
        with self.assertRaisesRegex(ValueError, "heap floor"):
            self.verify(data, symbols, left=4)
        for at, reason in ((0x300, "differs from its source"), (0x318, "does not go back"), (0x700, "patch record"), (0x398, "does not go back"), (0x780, "patch record"),
                           (0x318 + 0x40 * 8, "ce_value_entry does not go back"), (0x700 + 0x40 * 12, "patch record")):
            wrong = copy.copy(data)
            wrong[at] ^= 2
            with self.assertRaisesRegex(ValueError, reason):
                self.verify(wrong, symbols)
        for address in ce.FORBIDDEN:
            wrong = copy.copy(data)
            struct.pack_into("<I", wrong, 0xB00, address | 1)
            with self.assertRaisesRegex(ValueError, "motion sensors"):
                self.verify(wrong, symbols)


if __name__ == "__main__":
    unittest.main()
