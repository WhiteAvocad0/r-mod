"""Builds without a ROM dump: the copy in the camera (src/r5_221/startup_copy.c) on an invented ROM, the committed
checksums, and mock builds of shutter-feedback and extras. No ROM and no ARM toolchain needed."""
import contextlib
import ctypes
import io
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src" / "r5_221"
XPAN = ROOT / "src" / "experimental" / "xpan"
for _path in (ROOT / "tools", XPAN / "tools", ROOT / "tests"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import build as build_mod  # noqa: E402
import feature_contract  # noqa: E402
import no_dump  # noqa: E402
import screenshot as sc  # noqa: E402
import xpan_build  # noqa: E402
from contracts import MANIFEST, TARGET_CONTRACT, XPAN_TARGET_CONTRACT  # noqa: E402
from host_cc import find_host_cc  # noqa: E402
from test_canon_start import code_of  # noqa: E402
from test_audio_profile import build_wav_bytes  # noqa: E402
from test_build_cli import write_e2e_mock_toolchain  # noqa: E402
from test_contracts import make_synthetic_contract_and_rom  # noqa: E402
from test_extras_profile import write_crop_off_mock_toolchain  # noqa: E402

BASE, STARTUP = MANIFEST["rom_base"], MANIFEST["main_start"] - MANIFEST["rom_base"]
# Regions of a made-up ROM: a page, the startup block, one that begins and ends inside a word, and the last bytes of the ROM
ROM_BYTES = STARTUP + 0x2000
REGIONS = [{"name": n, "address": BASE + a, "bytes": size} for n, a, size in (
    ("page", 0x3000, 4096), ("startup", STARTUP, 4096), ("odd", 0x5076, 27), ("last", ROM_BYTES - 16, 16))]
UNTOUCHED = 0xA5A5A5A5  # what the memory for the copy holds before


class CopyInTheCamera(unittest.TestCase):
    """startup_from_camera, compiled for the PC, on an invented ROM."""

    @classmethod
    def setUpClass(cls):
        """Compiles startup_copy.c and invents ROM, regions and branches."""
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        lib = Path(cls.tmp.name) / "startup_copy.so"
        proc = subprocess.run(
            [find_host_cc(), "-std=c11", "-shared", "-fPIC", "-Wall", "-Wextra", "-Werror", "-I", str(SRC),
             str(SRC / "startup_copy.c"), "-o", str(lib)], capture_output=True, text=True)
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)
        cls.function = ctypes.CDLL(str(lib)).startup_from_camera
        cls.function.argtypes = [ctypes.c_void_p] * 3
        cls.function.restype = ctypes.c_uint
        rom = bytearray(random.Random(2).randbytes(ROM_BYTES))
        for p in MANIFEST["patches"]:
            rom[STARTUP + p["offset"] : STARTUP + p["offset"] + 4] = bytes.fromhex(p["expected"])
        cls.rom = bytes(rom)
        cls.checksums = {}
        for entry in REGIONS:
            start, words = no_dump.whole_words(entry)
            cls.checksums[no_dump.key(entry)] = feature_contract.checksum(cls.rom[start - BASE : start - BASE + 4 * words])
        cls.ours = bytearray(no_dump.stand_in())
        for n, p in enumerate(MANIFEST["patches"]):
            cls.ours[p["offset"] : p["offset"] + 4] = struct.pack("<I", 0xF800D000 + n)  # some instruction, each another

    def run_copy(self, rom=None, checksums=None):
        """Its answer and the block that it wrote."""
        text = no_dump.facts(REGIONS, checksums or self.checksums, bytes(self.ours))
        words = [int(v, 16) for line in text.splitlines() for v in line.removeprefix(".word ").split(", ")]
        rom = self.rom if rom is None else rom
        to = (ctypes.c_uint32 * (1 + 1024 + 1))(*[UNTOUCHED] * 1026)  # a word before the block and one behind it
        ok = self.function(ctypes.byref(to, 4), (ctypes.c_uint32 * (len(rom) // 4)).from_buffer_copy(rom),
                           (ctypes.c_uint32 * len(words))(*words))
        self.assertEqual((to[0], to[1025]), (UNTOUCHED, UNTOUCHED), "wrote outside the block")
        return ok, bytes(to)[4:-4]

    def test_canons_block_with_our_branches(self):
        ok, block = self.run_copy()
        expected = bytearray(self.rom[STARTUP : STARTUP + 4096])
        for p in MANIFEST["patches"]:
            expected[p["offset"] : p["offset"] + 4] = self.ours[p["offset"] : p["offset"] + 4]
        self.assertEqual(ok, 1)
        self.assertEqual(block, bytes(expected))

    def test_one_wrong_byte_in_a_region_is_refused_before_anything_is_written(self):
        for entry in REGIONS:
            start = entry["address"] - BASE
            for at in (start, start + entry["bytes"] // 2, start + entry["bytes"] - 1):
                with self.subTest(region=entry["name"], at=hex(at)):
                    rom = bytearray(self.rom)
                    rom[at] ^= 0x10
                    ok, block = self.run_copy(bytes(rom))
                    self.assertEqual((ok, block), (0, UNTOUCHED.to_bytes(4, "little") * 1024))

    def test_another_instruction_at_a_branch_is_refused(self):
        # The checksum fits here, so only the comparison at the branch itself can refuse it.
        for p in MANIFEST["patches"]:
            for at in (0, 3):
                rom = bytearray(self.rom)
                rom[STARTUP + p["offset"] + at] ^= 1
                sums = dict(self.checksums)
                sums[no_dump.key(REGIONS[1])] = feature_contract.checksum(rom[STARTUP : STARTUP + 4096])
                self.assertEqual(self.run_copy(bytes(rom), sums)[0], 0, p)


class CommittedChecksums(unittest.TestCase):
    """The file with the checksums: complete, readable, and what is refused."""

    def test_each_region_that_a_dump_build_verifies_has_one(self):
        sums = no_dump.load_checksums()
        wanted = {no_dump.key(e) for e in no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, no_dump.EXTRAS)}
        self.assertEqual(set(sums), wanted)
        self.assertTrue(set(map(no_dump.key, no_dump.regions())) <= wanted)

    def test_each_page_that_an_extras_image_uses_has_one(self):
        pages = no_dump.page_checksums(no_dump.load_checksums())
        for extensions in (xpan_build._optional_extensions(*on, False) for on in (
                (True, False, False), (False, True, False), (False, False, True), (True, True, True))):
            contract, hooks, _ = feature_contract.load_hooks(optional_extensions=extensions, crop=False)
            used = {int(v, 16) for v in contract["source_guard_pages"]} | {int(h["va"], 16) & ~4095 for h in hooks}
            self.assertFalse(used - set(pages), extensions)

    def test_the_file_is_up_to_date(self):
        """It says what the contracts say. If this fails: python3 tools/no_dump.py"""
        self.assertEqual(no_dump.CHECKSUMS_PATH.read_text(encoding="utf-8"), no_dump.checksums_file(no_dump.load_checksums()))
        with contextlib.redirect_stdout(io.StringIO()) as said:
            self.assertEqual(no_dump.main(["--check"]), 0)
        self.assertIn("up to date. The checksums were not compared", said.getvalue())

    def test_each_region_has_a_name_and_a_purpose_and_stands_there_once(self):
        groups = json.loads(no_dump.CHECKSUMS_PATH.read_text(encoding="utf-8"))["groups"]
        self.assertEqual([g["needed_by"] for g in groups], [name for name, _ in no_dump.GROUPS.values()])
        rows = [r for g in groups for r in g["regions"]]
        self.assertTrue(all(g["why"] for g in groups) and all(r["name"] and r["purpose"] for r in rows))
        self.assertEqual(len({r["name"] for r in rows}), len(rows))
        self.assertEqual(len({(r["address"], r["bytes"]) for r in rows}), len(rows))

    def test_a_region_without_a_purpose_or_with_a_name_twice_stops_the_tool(self):
        for change, message in (({"purpose": " "}, "witness_sleep in code_fingerprints: no purpose"),
                                ({"name": "bzero"}, "bzero: two regions with this name")):
            entries = [{**e, **change} if e["name"] == "witness_sleep" else e for e in TARGET_CONTRACT["code_fingerprints"]]
            with self.assertRaisesRegex(ValueError, message):
                no_dump.described(({**TARGET_CONTRACT, "code_fingerprints": entries}, XPAN_TARGET_CONTRACT))

    def test_a_file_that_was_changed_by_hand_is_found_and_repaired(self):
        good = no_dump.CHECKSUMS_PATH.read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as tmp, contextlib.redirect_stdout(io.StringIO()) as said:
            path = Path(tmp) / "checksums.json"
            path.write_text(good.replace("fills memory with zeros", "fills memory with ones"), encoding="utf-8")
            with mock.patch.object(no_dump, "CHECKSUMS_PATH", path):
                self.assertEqual(no_dump.main(["--check"]), 1)
                self.assertEqual(no_dump.main([]), 0)
            self.assertEqual(path.read_text(encoding="utf-8"), good)
        self.assertIn("NOT up to date", said.getvalue())

    def test_a_region_or_a_key_that_stands_there_twice_is_refused(self):
        good = no_dump.CHECKSUMS_PATH.read_text(encoding="utf-8")
        row = next(line for line in good.splitlines() if '"witness_sleep"' in line)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "checksums.json"
            for text, message in ((good.replace(row, row + "\n" + row), "a region stands there twice"),
                                  (good.replace(row, row.replace('"checksum"', '"checksum": "0x00000001", "checksum"')), "twice"),
                                  (good.replace(row, row.replace('"checksum": "0x', '"checksum": "-0x')), "8 capital hex digits"),
                                  (good.replace(row, re.sub(r'"checksum": "\w+"', '"checksum": null', row)), "8 capital hex digits")):
                self.assertNotEqual(text, good)
                path.write_text(text, encoding="utf-8")
                with mock.patch.object(no_dump, "CHECKSUMS_PATH", path), self.assertRaisesRegex(ValueError, message):
                    no_dump.main([])

    def test_a_region_without_a_checksum_is_refused(self):
        sums = no_dump.load_checksums()
        del sums[no_dump.key(TARGET_CONTRACT["code_fingerprints"][0])]
        with self.assertRaisesRegex(ValueError, "no checksum for"):
            no_dump.facts(no_dump.regions(), sums, no_dump.stand_in())

    def test_the_copy_has_to_lie_in_the_start_part(self):
        base = MANIFEST["autoexec_base"]
        no_dump.check_linked({"startup_from_camera": base + 0x3C, "_resident_load_offset": 0x40})
        for at in (base - 4, base + 0x40, MANIFEST["resident_base"]):
            with self.assertRaisesRegex(ValueError, "outside the start part"):
                no_dump.check_linked({"startup_from_camera": at, "_resident_load_offset": 0x40})


def link_the_copy(bin_dir):
    """Let the mock toolchains of the other tests link startup_from_camera too."""
    for driver in bin_dir.glob("_mock*driver.py"):
        text = driver.read_text()
        assert text.count('"_resident_load_offset": load_offset,') == 1
        driver.write_text(text.replace('"_resident_load_offset": load_offset,', '"_resident_load_offset": load_offset, '
                                       '"startup_from_camera": MANIFEST["autoexec_base"] + 0x20,'))


class MockBuilds(unittest.TestCase):
    """Whole builds without a dump, with tools of the compiler that only pretend."""

    def setUp(self):
        """An empty folder for each test."""
        tmp = tempfile.TemporaryDirectory(prefix="r5-no-dump-")
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "out"
        (self.root / "tc").mkdir()

    def build(self, **kwargs):
        """A build with these options."""
        with mock.patch.dict(os.environ, {}, clear=True):
            return build_mod.build_image(rom_path=None, toolchain_dir=self.root / "tc", output_dir=self.out, **kwargs)

    def check_output(self, record):
        """What every build without a dump has to have."""
        self.assertIsNone(record["caller_input_hashes"]["rom"])
        self.assertIsNone(record["rom_admission"]["sha256"])
        self.assertIs(record["configuration"]["startup_from_camera"], True)
        block = bytearray((self.out / "startup.bin").read_bytes())
        for p in MANIFEST["patches"]:
            self.assertNotEqual(block[p["offset"] : p["offset"] + 4].hex(), p["expected"])
            block[p["offset"] : p["offset"] + 4] = bytes(4)
        self.assertEqual(block, bytes(4096), "startup.bin may hold our branches only")
        self.assertIn(b"ROM_SHA256=" + b"0" * 64 + b"\n", (self.out / "witness-template.bin").read_bytes())
        self.assertIn(no_dump.DEFINE, (self.out / "firmware.inc").read_text())
        self.assertEqual((self.out / "build.log").read_text().count('startup_copy.c"'), 1)
        rows = (self.out / "startup-facts.inc").read_text().splitlines()
        self.assertEqual(len(rows), 1 + record["rom_admission"]["camera_checked_regions"] + len(MANIFEST["patches"]))
        self.assertIn("tools/no_dump.py", record["inputs"])

    def test_shutter_feedback(self):
        write_e2e_mock_toolchain(self.root / "tc", MANIFEST)
        link_the_copy(self.root / "tc")
        (self.root / "a.wav").write_bytes(build_wav_bytes(struct.pack("<16h", *range(16))))
        record = self.build(startup_wav=self.root / "a.wav", shutter_wav=self.root / "a.wav")
        self.check_output(record)
        self.assertEqual(record["rom_admission"]["camera_checked_regions"], len(TARGET_CONTRACT["code_fingerprints"]))

    def test_extras(self):
        write_crop_off_mock_toolchain(self.root / "tc", MANIFEST)
        link_the_copy(self.root / "tc")
        with mock.patch.object(sc, "verify_linked", lambda *a, **k: {"trigger": "rate"}):
            record = self.build(profile="extras", screenshot="rate")
        self.check_output(record)
        self.assertEqual((self.out / "target-page.bin").read_bytes(), bytes(4096))
        self.assertIsNone(json.loads((self.out / "feature-contract.json").read_text())["source_page_sha256"])
        targets = (self.out / "feature-targets.h").read_text()
        page = no_dump.page_checksums(no_dump.load_checksums())[0xE04A8000]
        self.assertIn(hex(page) + "u", targets)

    def test_a_dump_build_has_nothing_of_it(self):
        manifest, contract, rom = make_synthetic_contract_and_rom()
        write_e2e_mock_toolchain(self.root / "tc", manifest)
        (self.root / "a.wav").write_bytes(build_wav_bytes(struct.pack("<16h", *range(16))))
        (self.root / "rom.bin").write_bytes(bytes(rom))
        with mock.patch.dict(os.environ, {}, clear=True):
            record = build_mod.build_image(
                rom_path=self.root / "rom.bin", startup_wav=self.root / "a.wav", shutter_wav=self.root / "a.wav",
                toolchain_dir=self.root / "tc", output_dir=self.out, manifest=manifest, target_contract=contract)
        self.assertNotIn("startup_from_camera", record["configuration"])
        self.assertNotIn(no_dump.DEFINE, (self.out / "firmware.inc").read_text())
        self.assertFalse((self.out / "startup-facts.inc").exists())
        self.assertNotIn("startup_copy", (self.out / "build.log").read_text())

    def test_the_crop_still_needs_a_dump(self):
        with self.assertRaisesRegex(ValueError, "required for --profile xpan-crop: --rom"):
            self.build(profile="xpan-crop")
        with self.assertRaisesRegex(ValueError, "the XPan crop needs a ROM dump"):
            xpan_build.admit_xpan_rom(None, indicator=None, stop_indicator=None)
        proc = subprocess.run(
            [sys.executable, str(ROOT / "tools" / "build.py"), "--profile", "xpan-crop", "--toolchain", "t",
             "--output", str(self.out)], capture_output=True, text=True)
        self.assertEqual(proc.returncode, 2)
        self.assertIn("required for --profile xpan-crop: --rom", proc.stderr)
        self.assertFalse(self.out.exists())


class HandoffSource(unittest.TestCase):
    """The assembler side: compare first, copy later, and Canon's start as the way back."""

    def test_both_check_before_anything_is_copied_and_fall_back_to_canon(self):
        blocks = []
        for path in (SRC / "handoff.S", XPAN / "resident" / "handoff.S"):
            text = code_of(path)
            before, rest = text.split(".ifdef FW_STARTUP_FROM_CAMERA\n", 1)
            block, after = rest.split(".endif\n", 1)
            self.assertTrue(before.endswith(" bne secondary_wait\n"))
            self.assertTrue(after.startswith(" ldr r0, =_resident_load_offset\n"))
            self.assertTrue(block.endswith(" blx startup_from_camera\n mov sp, r9\n cmp r0, #0\n beq canon_start\n"))
            self.assertIn('startup_facts:\n.include "startup-facts.inc"\n', after)
            blocks.append(block)
        self.assertEqual(*blocks)


if __name__ == "__main__":
    unittest.main()
