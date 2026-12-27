"""Builds without a ROM dump: the copy in the camera (src/r5_221/startup_copy.c) on an invented ROM, the committed
checksums, R Mod's own part of the XPan crop's tables, and mock builds of every profile. No ROM and no ARM toolchain needed."""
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
import frame_row_profile  # noqa: E402
import menu_vector  # noqa: E402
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
from test_xpan_build_cli import write_xpan_mock_toolchain  # noqa: E402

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

    AT = 0x200000  # where the block is linked, for the places of the pieces
    PIECES = [no_dump.Piece(BASE + 0x3008, AT - 48, 16), no_dump.Piece(BASE + 0x3FF0, AT + 4096 + 8, 12),
              no_dump.Piece(BASE + ROM_BYTES - 16, AT + 4096 + 32, 16)]

    def run_pieces(self, rom=None, checksums=None, pieces=None):
        """Its answer, and the memory around the block: 64 bytes before it, the block, 64 bytes behind it."""
        text = no_dump.facts(REGIONS, checksums or self.checksums, bytes(self.ours), pieces=pieces or self.PIECES,
                             startup_address=self.AT)
        words = [int(v, 16) for line in text.splitlines() for v in line.removeprefix(".word ").split(", ")]
        rom = self.rom if rom is None else rom
        memory = (ctypes.c_uint32 * (16 + 1024 + 16))(*[UNTOUCHED] * 1056)
        ok = self.function(ctypes.byref(memory, 64), (ctypes.c_uint32 * (len(rom) // 4)).from_buffer_copy(rom),
                           (ctypes.c_uint32 * len(words))(*words))
        return ok, bytes(memory)

    def test_pieces_of_the_rom_go_to_their_places_before_and_behind_the_block(self):
        ok, memory = self.run_pieces()
        self.assertEqual(ok, 1)
        expected = bytearray(UNTOUCHED.to_bytes(4, "little") * 1056)
        expected[64 : 64 + 4096] = self.run_copy()[1]
        for piece in self.PIECES:
            at = 64 + piece.to - self.AT
            expected[at : at + piece.size] = self.rom[piece.rom - BASE : piece.rom - BASE + piece.size]
        self.assertEqual(memory, bytes(expected))

    def test_no_piece_is_written_when_a_region_or_a_branch_differs(self):
        untouched = UNTOUCHED.to_bytes(4, "little") * 16
        for entry in REGIONS:
            rom = bytearray(self.rom)
            rom[entry["address"] - BASE + entry["bytes"] - 1] ^= 0x40
            ok, memory = self.run_pieces(bytes(rom))
            self.assertEqual((ok, memory), (0, UNTOUCHED.to_bytes(4, "little") * 1056), entry["name"])
        rom = bytearray(self.rom)
        rom[STARTUP + MANIFEST["patches"][-1]["offset"]] ^= 1
        sums = {**self.checksums, no_dump.key(REGIONS[1]): feature_contract.checksum(rom[STARTUP : STARTUP + 4096])}
        ok, memory = self.run_pieces(bytes(rom), sums)
        self.assertEqual((ok, memory[:64], memory[-64:]), (0, untouched, untouched))

    def test_a_piece_has_to_lie_in_a_compared_region_and_on_whole_words(self):
        for piece, message in ((no_dump.Piece(BASE + 0x4000, self.AT, 4), "lies in no region"),
                               (no_dump.Piece(BASE + 0x3FFC, self.AT, 8), "lies in no region"),
                               (no_dump.Piece(BASE + 0x3002, self.AT, 4), "whole words"),
                               (no_dump.Piece(BASE + 0x3000, self.AT + 2, 4), "whole words"),
                               (no_dump.Piece(BASE + 0x3000, self.AT, 6), "whole words")):
            with self.assertRaisesRegex(ValueError, message):
                self.run_pieces(pieces=[piece])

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
        wanted = {no_dump.key(e) for e in no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, no_dump.EXTRAS, True)}
        self.assertEqual(set(sums), wanted)
        self.assertTrue(set(map(no_dump.key, no_dump.regions())) <= wanted)

    def test_an_xpan_image_compares_what_the_admission_of_a_dump_verifies(self):
        """The same regions as admit_xpan_rom_with_provenance, for every choice of options; extras without the crop too."""
        for crop in (True, False):
            for on in ((), ("record_indicator",), ("screenshot", "shutter_count"), no_dump.EXTRAS):
                on = tuple(name for name in on if crop or name != "crop_ratio")
                verified = [*TARGET_CONTRACT["code_fingerprints"],
                            *((XPAN_TARGET_CONTRACT["framing_table"], XPAN_TARGET_CONTRACT["menu_vector_resource"]) if crop else ()),
                            *XPAN_TARGET_CONTRACT["boot_tables"], *XPAN_TARGET_CONTRACT["extra_code_fingerprints"],
                            *(e for name in on for e in XPAN_TARGET_CONTRACT[name + "_code_fingerprints"])]
                compared = no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, on, crop)
                self.assertEqual(set(map(no_dump.key, compared)), set(map(no_dump.key, verified)), (crop, on))
        with self.assertRaisesRegex(ValueError, "the crop ratio needs the XPan crop"):
            no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, ("crop_ratio",))

    def test_each_page_that_an_xpan_image_uses_has_one_and_the_route_words_lie_in_one(self):
        pages = no_dump.page_checksums(no_dump.load_checksums())
        for on in ((False,) * 4, (True, False, False, False), (False, True, True, False), (True,) * 4):
            extensions = xpan_build._optional_extensions(*on[:3], True, on[3])
            contract, hooks, _ = feature_contract.load_hooks(optional_extensions=extensions)
            used = {int(v, 16) for v in contract["source_guard_pages"]} | {int(h["va"], 16) & ~4095 for h in hooks}
            names = tuple(n for n, yes in zip(("record_indicator", "screenshot", "shutter_count", "crop_ratio"), on, strict=True) if yes)
            self.assertEqual(xpan_build._selected_extras(*on[:3], *(False,) * (len(no_dump.EXTRAS) - 4), on[3]), names)
            compared = {e["address"] for e in no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, names, True) if e["bytes"] == 4096}
            self.assertFalse(used - set(pages), extensions)
            self.assertFalse(used - compared, extensions)
            for _role, address, _raw in xpan_build.playback_mask_profile.ROUTE_WORDS:
                self.assertIn(address & ~4095, compared)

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

    def test_the_names_of_the_sources_stand_at_their_region(self):
        holds = {r["name"]: r["holds"] for g in no_dump.described().values() for r in g.values() if "holds" in r}
        self.assertEqual(holds["witness_sleep"], ["SLEEP_MS"])
        self.assertIn("SLEEP_MS", holds["xpan_page_e07f1000"])
        self.assertEqual(holds["shutter_count_total_english"], ["TEXT_MANUAL_URL"])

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

    def test_linked_facts_name_the_compared_page_and_copy_from_it(self):
        entries = no_dump.regions()
        piece = no_dump.Piece(MANIFEST["main_start"], 0x208000, 4096)
        for pieces in ([], [piece]):
            text = no_dump.facts(entries, no_dump.load_checksums(), no_dump.stand_in(), pieces=pieces,
                                 startup_address=0x200000, linked=True)
            rows = [line.removeprefix(".word ").split(", ") for line in text.splitlines()]
            self.assertEqual([int(v, 16) for v in rows[0]], [len(entries), len(MANIFEST["patches"]), STARTUP, len(pieces)])
            self.assertEqual(len(rows), 1 + len(entries) + len(MANIFEST["patches"]) + len(pieces))
            self.assertTrue(all(len(row) == 3 for row in rows[1:]))
            self.assertIn(["canon_code_e0100000 - 0xe0000000", "0x400", "canon_sum_e0100000"], rows)
            self.assertTrue(any(row[1].startswith("canon_branch_") for row in rows))
            if pieces:
                self.assertEqual(rows[-1], ["canon_code_e0100000 - 0xe0000000 + 0x0", "0x8000", "0x400"])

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


def invented_resource(rng) -> bytes:
    """A menu symbol laid out as Canon's: 88 bytes of headers, four outlines, 92 bytes behind them. All values invented."""
    paths = [{"segments": [2, *[4] * n, 0], "coordinates": [rng.randrange(900) for _ in range(2 * n + 2)]} for n in (8, 60, 8, 50)]
    group = menu_vector.pack_paths(paths)
    head = bytearray(rng.randbytes(88))
    struct.pack_into("<HHII", head, 0, 0x9999, 12, 0, 6)
    struct.pack_into("<HH", head, 12, 0x1112, 60)
    struct.pack_into("<H", head, 52, 4)
    struct.pack_into("<HH", head, 72, 0xBBB0, 16)
    tail = bytearray(rng.randbytes(92))
    at = 0
    for tag, size in ((0x2220, 20), (0x2222, 16), *[(0xAAAC, 12)] * 4, (0xEEEE, 4), (0xFFFF, 4)):
        struct.pack_into("<HH", tail, at, tag, size)
        if tag == 0xAAAC:
            struct.pack_into("<HHHH", tail, at + 4, 0, 1, 1 + (at - 36) // 12, 0)
        at += size
    data = bytearray(bytes(head) + group + bytes(tail))
    struct.pack_into("<I", data, 4, len(data))
    struct.pack_into("<I", data, 16, len(data))
    struct.pack_into("<I", data, 20, 88 + len(group) - 12)
    return bytes(data)


class OwnPartOfTheCrop(unittest.TestCase):
    """What an XPan image built without a dump holds of the framing rows and of the menu symbol: R Mod's own numbers, and
    empty places that the camera fills. Filled from an invented ROM it has to be what a build with that ROM makes."""

    def filled(self, own, pieces, rom, base):
        out = bytearray(own)
        for address, offset, size in pieces:
            self.assertFalse(any(out[offset : offset + size]), "a place for Canon's bytes is not empty")
            out[offset : offset + size] = rom[address - base : address - base + size]
        return bytes(out)

    def test_the_framing_rows_hold_three_numbers_of_ours_each_and_nothing_else(self):
        profile = frame_row_profile.build_profile_without_rom(identity=no_dump.IDENTITY)
        table = frame_row_profile.case_bytes(profile)
        self.assertEqual(len(table), 12 * 96)
        words = list(struct.unpack("<288I", table))
        for case, changed in enumerate(frame_row_profile.PROJECTED):
            for word, value in zip(frame_row_profile.CHANGED_WORDS, changed):
                self.assertEqual(words[case * 24 + 12 + word], value)
                words[case * 24 + 12 + word] = 0
        self.assertFalse(any(words))
        pieces = frame_row_profile.camera_pieces()
        self.assertEqual(sum(size for _a, _o, size in pieces), 12 * (48 + 36))
        covered = sorted((offset, offset + size) for _a, offset, size in pieces)
        self.assertTrue(all(a[1] <= b[0] for a, b in zip(covered, covered[1:])), "two pieces share a byte")
        header = frame_row_profile.render_header(profile)
        self.assertIn(" {{0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u,0u},{0u,0u,0u,0u,0u,0u,0u,378u,0u,152u,0u,152u}},", header)

    def test_filled_from_an_invented_table_the_rows_are_those_of_a_build_with_it(self):
        from test_xpan_contracts import _synthetic_framing_table
        table = _synthetic_framing_table()
        rom = bytes(frame_row_profile.TABLE_OFFSET) + table
        with_rom = frame_row_profile.build_profile_from_rom(
            rom + bytes(frame_row_profile.ROM_BYTES - len(rom)), rom_sha256=no_dump.IDENTITY,
            expected_table_sha256=__import__("hashlib").sha256(table).hexdigest())
        projected = tuple(tuple(item["projected"][w] for w in frame_row_profile.CHANGED_WORDS) for item in with_rom["admitted"])
        own = frame_row_profile.case_bytes(frame_row_profile.build_profile_without_rom(identity=no_dump.IDENTITY, projected=projected))
        self.assertEqual(self.filled(own, frame_row_profile.camera_pieces(), rom, frame_row_profile.ROM_BASE),
                         frame_row_profile.case_bytes(with_rom))

    def test_the_menu_symbol_holds_our_outlines_and_lengths_and_nothing_else(self):
        vector, proof = menu_vector.build_without_rom()
        self.assertEqual((len(vector), proof["own_part_sha256"]), (menu_vector.XPAN_LINEAR_BYTES, menu_vector.XPAN_OWN_SHA))
        self.assertIsNone(proof["source_sha256"])
        pieces = menu_vector.camera_pieces()
        self.assertEqual(sum(size for _a, _o, size in pieces), 180 - 12)
        self.assertEqual(menu_vector.own_part(vector), vector)
        left = bytearray(vector)
        left[88 : len(vector) - 92] = bytes(len(vector) - 180)
        self.assertEqual(struct.unpack_from("<I", left, 4) + struct.unpack_from("<2I", left, 16), (680, 680, 576))
        for field in menu_vector.LENGTH_FIELDS:
            left[field : field + 4] = bytes(4)
        self.assertFalse(any(left), "something else than our outlines and the three lengths")

    def test_filled_from_an_invented_resource_the_symbol_is_that_of_a_build_with_it(self):
        rng = random.Random(7)
        resource = invented_resource(rng)
        font = json.loads(menu_vector.FONT_PATH.read_text())
        with_rom, _facts, _proof = menu_vector.make(resource, font, linearize=True)
        bounds = menu_vector.control_bounds(menu_vector.decode(resource)["paths"])
        own, _ = menu_vector.build_without_rom(bounds=bounds)
        base = 0xE3000000
        pieces = menu_vector.camera_pieces(base, len(resource), len(own))
        self.assertEqual(self.filled(own, pieces, resource, base), with_rom)
        self.assertEqual(menu_vector.own_part(with_rom, pieces), own)


def link_the_copy(bin_dir):
    """Let the mock toolchains of the other tests link startup_from_camera too."""
    for driver in bin_dir.glob("_mock*driver.py"):
        text = driver.read_text()
        assert text.count('"_resident_load_offset": load_offset,') == 1
        driver.write_text(text.replace('"_resident_load_offset": load_offset,', '"_resident_load_offset": load_offset, '
                                       '"startup_from_camera": MANIFEST["autoexec_base"] + 0x20,'))


def link_the_crop_places(bin_dir, tables, folded=False):
    """Let the XPan mock toolchain link what an XPan build without a dump looks for: the menu vector, the framing tables (one
    in each object that includes the header), and objects that hold the table as the compiler would lay it out.
    folded: the object also depends on one of Canon's numbers, as if the compiler had worked it into the code."""
    driver = bin_dir / "_mock_xpan_driver.py"
    text = driver.read_text()

    def rep(old, new):
        nonlocal text
        assert text.count(old) == 1, old
        text = text.replace(old, new)

    rep("def compute_symbols():", f"TABLES = {tables}\nFOLDED = {folded}\n" + r'''import re

def row_table(header):
    rows = re.findall(r"^ \{\{([0-9u,]+)\},\{([0-9u,]+)\}\},$", Path(header).read_text(), re.M)
    return b"".join(struct.pack("<24I", *(int(v.rstrip("u")) for part in row for v in part.split(","))) for row in rows)

def compute_symbols():''')
    rep('root_addr = (syms["sound_boot_state"] + 16383) & ~16383',
        'syms["menu_vector"] = syms["sound_boot_state"] + 64\n'
        '    root_addr = (syms["sound_boot_state"] + 64 + 704 + 1152 * TABLES + 16383) & ~16383')
    rep('    out_obj.write_bytes(b"ELF_OBJ_MOCK")', '''    source = next(a for a in args if a.endswith((".c", ".S")))
    body = b"ELF_OBJ_MOCK"
    if Path(source).name in ("frame_native.c", "frame_row.c", "crop_ratio.c"):
        includes = [args[i + 1] for i, a in enumerate(args) if a == "-I"]
        header = next(Path(d) / n for d in includes for n in ("frame_row_constants.h", "frame-row/frame_row_constants.h")
                      if (Path(d) / n).is_file())
        table = row_table(header)
        body += table + (bytes([any(table[:4])]) if FOLDED else b"")
    out_obj.write_bytes(body)''')
    rep('        print(f"{v:08x} T {k}")', '''        print(f"{v:08x} T {k}")
    for n in range(TABLES):
        print(f"{compute_symbols()['menu_vector'] + 704 + 1152 * n:08x} t xpan_frame_row_cases")''')
    rep('    struct.pack_into("<II", buf, len(buf) - 8, 0xE12FFF13, 0xCCCCCCCC)', '''    vector = (out_dir / "menu-vector.bin").read_bytes()
    buf[loc("menu_vector") : loc("menu_vector") + len(vector)] = vector
    table = row_table(out_dir / "frame-row" / "frame_row_constants.h")
    for n in range(TABLES):
        at = loc("menu_vector") + 704 + 1152 * n
        buf[at : at + len(table)] = table
    struct.pack_into("<II", buf, len(buf) - 8, 0xE12FFF13, 0xCCCCCCCC)''')
    driver.write_text(text)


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
            return build_mod.build_image(rom_path=None, toolchain_dir=self.root / "tc", output_dir=self.out,
                                         firmware=None if kwargs.get("profile") == "xpan-crop" else "2.2.1", **kwargs)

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
        self.assertEqual(len(rows), 1 + record["rom_admission"]["camera_checked_regions"] + len(MANIFEST["patches"])
                         + record["rom_admission"].get("camera_copied_pieces", 0))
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
        # the camera copies Canon's first page into the empty one
        self.assertEqual((record["rom_admission"]["camera_copied_pieces"], record["rom_admission"]["camera_copied_bytes"]), (1, 4096))
        self.assertRegex((self.out / "startup-facts.inc").read_text().splitlines()[-1], r"^\.word 0x100000, 0x[0-9a-f]+, 0x400$")

    def xpan(self, **options):
        """An XPan build without a dump; the owners of the options that the mock linker has no symbols for are left out."""
        write_xpan_mock_toolchain(self.root / "tc", MANIFEST)
        link_the_copy(self.root / "tc")
        link_the_crop_places(self.root / "tc", 3 if options.get("crop_ratio") else 2)
        owners = [(owner, "verify_linked") for owner in (xpan_build.ri, sc, xpan_build.shc, xpan_build.cr)]
        with contextlib.ExitStack() as stack:
            for owner, name in (*owners, (xpan_build.shc, "check_object")):
                stack.enter_context(mock.patch.object(owner, name, lambda *a, **k: {}))
            return self.build(profile="xpan-crop", **options)

    def check_xpan(self, record, tables):
        self.check_output(record)
        admission = record["rom_admission"]
        self.assertEqual(record["firmware"]["starts_on"], ["2.2.1"])
        self.assertNotIn("FW_FIRMWARE_TABLES", (self.out / "firmware.inc").read_text())
        self.assertEqual((admission["camera_copied_pieces"], admission["camera_copied_bytes"]),
                         (1 + 4 + 48 * tables, 4096 + 168 + 12 * 84 * tables))
        self.assertNotIn("xpan_crop", admission)
        self.assertEqual((self.out / "menu-vector.bin").read_bytes(), menu_vector.build_without_rom()[0])
        header = (self.out / "frame-row" / "frame_row_constants.h").read_text()
        self.assertEqual(header, frame_row_profile.render_header(frame_row_profile.build_profile_without_rom(identity=no_dump.IDENTITY)))
        self.assertEqual((self.out / "target-page.bin").read_bytes(), bytes(4096))
        proof = record["configuration"]["menu_vector_proof"]
        self.assertTrue(proof["from_camera"])
        # the second compile with other values in Canon's places, of each object that holds the table
        log = (self.out / "build.log").read_text()
        self.assertEqual(log.count("row-check/frame_native.o"), 1)
        self.assertEqual(log.count("row-check/crop_ratio.o"), 1 if tables == 3 else 0)
        # the image itself: nothing in any place that the camera fills
        image, symbols = (self.out / "autoexec.bin").read_bytes(), json.loads((self.out / "symbols.json").read_text())
        rows = [[int(v, 16) for v in line.removeprefix(".word ").split(", ")]
                for line in (self.out / "startup-facts.inc").read_text().splitlines()]
        pieces = rows[-rows[0][3]:]
        self.assertEqual(len(pieces), admission["camera_copied_pieces"])
        for rom_offset, to, words in pieces:
            at = symbols["_resident_load_offset"] + ((symbols["copied_startup"] + to) & 0xFFFFFFFF) - symbols["_resident_start"]
            self.assertFalse(any(image[at : at + 4 * words]), hex(rom_offset))

    def test_xpan_crop(self):
        record = self.xpan()
        self.check_xpan(record, 2)
        self.assertEqual(record["rom_admission"]["camera_checked_regions"],
                         len(no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, (), True)))

    def test_xpan_crop_with_every_option(self):
        record = self.xpan(record_indicator="ding", record_stop_indicator="dong", screenshot="rate", shutter_count="both",
                           crop_ratio="camera")
        self.check_xpan(record, 3)
        extras = ("record_indicator", "screenshot", "shutter_count", "crop_ratio")
        self.assertEqual(record["rom_admission"]["camera_checked_regions"],
                         len(no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, extras, True)))

    def test_an_object_that_took_a_zero_for_one_of_canons_numbers_stops_the_build(self):
        write_xpan_mock_toolchain(self.root / "tc", MANIFEST)
        link_the_copy(self.root / "tc")
        link_the_crop_places(self.root / "tc", 2, folded=True)
        with self.assertRaisesRegex(ValueError, "frame_native.o depends on Canon's framing numbers"):
            self.build(profile="xpan-crop")
        self.assertFalse((self.out / "autoexec.bin").exists())

    def test_a_place_that_is_not_empty_in_the_image_stops_the_build(self):
        write_xpan_mock_toolchain(self.root / "tc", MANIFEST)
        link_the_copy(self.root / "tc")
        link_the_crop_places(self.root / "tc", 2)
        with mock.patch.object(menu_vector, "camera_pieces", lambda *a, **k: [(menu_vector.RESOURCE_VA, 4, 4)]), \
                self.assertRaisesRegex(ValueError, "is not empty in the image"):
            self.build(profile="xpan-crop")
        self.assertFalse((self.out / "autoexec.bin").exists())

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

    def test_the_command_line_takes_the_crop_without_a_dump(self):
        proc = subprocess.run(
            [sys.executable, str(ROOT / "tools" / "build.py"), "--profile", "xpan-crop", "--toolchain", str(self.root / "none"),
             "--output", str(self.out)], capture_output=True, text=True)
        self.assertNotIn("--rom", proc.stderr.splitlines()[-1])  # it gets as far as the missing toolchain
        self.assertNotEqual(proc.returncode, 0)
        self.assertFalse(self.out.exists())


class HandoffSource(unittest.TestCase):
    """The assembler side: compare first, copy later, and Canon's start as the way back."""

    def test_both_check_before_anything_is_copied_and_fall_back_to_canon(self):
        blocks = []
        for path in (SRC / "handoff.S", XPAN / "resident" / "handoff.S"):
            text = code_of(path)
            before, rest = text.split(".ifdef FW_STARTUP_FROM_CAMERA\n", 1)
            block, after = rest.split(" beq canon_start\n.endif\n", 1)
            block += " beq canon_start\n"
            self.assertTrue(before.endswith(" bne secondary_wait\n"))
            self.assertTrue(after.startswith(" ldr r0, =_resident_load_offset\n"))
            self.assertTrue(block.endswith(" blx startup_from_camera\n mov sp, r9\n.ifdef FW_FIRMWARE_TABLES\n mov r10, #FW_CHECK_FAILED\n.endif\n"
                                           " cmp r0, #0\n beq canon_start\n"))
            self.assertIn('startup_facts:\n.include "startup-facts.inc"\n', after)
            blocks.append(block)
        self.assertEqual(*blocks)


if __name__ == "__main__":
    unittest.main()
