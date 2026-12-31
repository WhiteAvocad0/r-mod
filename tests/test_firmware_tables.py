"""One image for several firmwares (tools/firmware_tables.py, src/r5_221/firmware_table.c, tools/canon_names.py), on an
invented ROM and invented numbers. No ROM and no ARM toolchain needed."""
import contextlib
import ctypes
import dataclasses
import io
import json
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest import mock
import zlib

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src" / "r5_221"
HANDOFFS = (SRC / "handoff.S", ROOT / "src" / "experimental" / "xpan" / "resident" / "handoff.S")
for _path in (ROOT / "tools", ROOT / "tests", ROOT / "src" / "experimental" / "xpan" / "tools", ROOT / "src" / "experimental" / "video_tools" / "tools"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import build as build_mod  # noqa: E402
import canon_names  # noqa: E402
import firmware_tables as ft  # noqa: E402
import image_format  # noqa: E402
import no_dump  # noqa: E402
import counted  # noqa: E402
import crop_ratio  # noqa: E402
import false_color  # noqa: E402
import false_color_key  # noqa: E402
import markers  # noqa: E402
import quick_row  # noqa: E402
import record_indicator  # noqa: E402
import scopes  # noqa: E402
import single_pass  # noqa: E402
import screenshot  # noqa: E402
import shutter_count  # noqa: E402
import video_menu  # noqa: E402
import video_page  # noqa: E402
import xpan_build  # noqa: E402
from contracts import MANIFEST, TARGET_CONTRACT, XPAN_TARGET_CONTRACT  # noqa: E402
from host_cc import find_host_cc  # noqa: E402
from test_canon_start import code_of  # noqa: E402

LOADER_BYTES, SUMMED = 0x100000, 0x40000
HEAD, ROW, FACTS = 32, 24, 32  # bytes of struct firmware_table, firmware_row and firmware_image (firmware_table.h)
MODEL, MODEL_PLACE = 0x80000999, LOADER_BYTES + SUMMED  # behind the invented ROMs
CAUSE = {name: int(value) for name, value in re.findall(r"FIRMWARE_(\w+) = (\d+)", (SRC / "firmware_table.h").read_text())}
STARTS, DAMAGED, STOPS = CAUSE["STARTS"], CAUSE["FILE_DAMAGED"], CAUSE["START_PART_DAMAGED"]
OTHER_IMAGE = CAUSE["TABLES_OF_ANOTHER_IMAGE"]
START_BYTES = 256


def checksum(rom: bytes, start: int = LOADER_BYTES) -> int:
    """The sum of Canon's program, as program_sum in firmware_table.c makes it."""
    return sum(struct.unpack(f"<{SUMMED // 4}I", rom[start : start + SUMMED])) & 0xFFFFFFFF


def linked(home: bytes, seed: int = 3, size: int = 504) -> bytes:
    """An invented image as the linker leaves it: random words, facts at the end of the start part, footer."""
    raw = bytearray(random.Random(seed).randbytes(size) + struct.pack("<2I", image_format.FOOTER_MAGIC, image_format.PLACEHOLDER))
    struct.pack_into("<8I", raw, START_BYTES - FACTS, 0x20201, checksum(home), MODEL, MODEL_PLACE, LOADER_BYTES, len(raw), 0, 0)
    return bytes(raw)


HOME_ROM = random.Random(5).randbytes(LOADER_BYTES + SUMMED)
ROM = random.Random(4).randbytes(LOADER_BYTES + SUMMED)
RAW = linked(HOME_ROM)
IMAGE = ft.with_checksums(RAW, START_BYTES)
WHERE = {8: "canon_a", 12: "canon_b", 100: "canon_a", 500: "canon_c"}
DIFFERENCES = {"canon_a": 0x10, "canon_b": -4, "canon_c": 0}


def invented(rom: bytes = ROM, **changes) -> ft.Firmware:
    """A firmware file for an invented ROM."""
    values = dict(
        firmware="1.2.3", boot_loader="0.99", started_on_camera=False, program_crc32=zlib.crc32(rom[LOADER_BYTES:][:SUMMED]),
        loader_crc32=zlib.crc32(rom[:LOADER_BYTES]), code={}, not_yet={}, numbers={"FIRMWARE_SUM": hex(checksum(rom))})
    return ft.Firmware(**{**values, **changes})


FIRMWARE = invented()


def tables(rows=((FIRMWARE, DIFFERENCES),), image=IMAGE, where=None) -> bytes:
    """What the builder puts behind the invented image."""
    return ft.pack(image, START_BYTES, WHERE if where is None else where, list(rows))


def with_list_checksum(block: bytes) -> bytes:
    """Tables after a change, with the right CRC-32 of the list: only the content is wrong."""
    rows, places = struct.unpack_from("<2I", block, 8)
    block = bytearray(block)
    struct.pack_into("<I", block, 24, 0)
    struct.pack_into("<I", block, 24, zlib.crc32(block[: HEAD + rows * ROW + places * 4]))
    return bytes(block)


def build_library(folder: str, *sources: str, flags=()) -> ctypes.CDLL:
    """Compiles sources of the camera for the PC."""
    lib = Path(folder) / "start.so"
    proc = subprocess.run(
        [find_host_cc(), "-std=c11", "-O2", "-shared", "-fPIC", "-Wall", "-Wextra", "-Werror", *flags, "-I", str(SRC),
         *(str(SRC / s) if "/" not in s else s for s in sources), "-o", str(lib)], capture_output=True, text=True)
    if proc.returncode != 0:
        raise AssertionError(proc.stdout + proc.stderr)
    return ctypes.CDLL(str(lib))


class InTheCamera(unittest.TestCase):
    """firmware_start on invented images and ROMs: right ones, damaged ones and mixed ones."""

    @classmethod
    def setUpClass(cls):
        """Compiles firmware_table.c."""
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.c = build_library(cls.tmp.name, "firmware_table.c").firmware_start
        cls.c.argtypes, cls.c.restype = [ctypes.c_void_p] * 3, ctypes.c_uint
        cls.roms = {rom: ctypes.create_string_buffer(rom, len(rom)) for rom in (ROM, HOME_ROM)}
        cls.tables = tables()
        cls.size = struct.unpack_from("<I", cls.tables, 20)[0]
        cls.list_bytes = HEAD + ROW + 3 * 4

    def start(self, data, rom=ROM):
        """(cause, the file afterwards), with the memory behind the file as the boot loader leaves it"""
        memory = ctypes.create_string_buffer(data + bytes(4096), len(data) + 4096)
        at = ctypes.addressof(memory)
        camera = self.roms.get(rom) or ctypes.create_string_buffer(rom, len(rom))
        cause = self.c(at, at + START_BYTES - FACTS, camera)
        self.assertEqual(memory.raw[len(data) :], bytes(4096), "wrote behind the file")
        return cause, memory.raw[: len(data)]

    def assert_refused(self, cause, data, rom=ROM):
        """It refuses for this reason and has changed nothing."""
        self.assertEqual(self.start(data, rom), (cause, data))

    def test_the_numbers_of_this_firmware_are_put_in(self):
        cause, after = self.start(IMAGE + self.tables)
        self.assertEqual(cause, STARTS)
        self.assertEqual(after, ft.add(IMAGE, WHERE, DIFFERENCES) + self.tables)
        for place, more in ((8, 0x10), (12, -4), (100, 0x10), (500, 0)):
            self.assertEqual(struct.unpack_from("<I", after, place)[0],
                             struct.unpack_from("<I", IMAGE, place)[0] + more & 0xFFFFFFFF)

    def test_on_its_home_firmware_nothing_is_changed_and_no_table_is_read(self):
        for behind in (self.tables, b"", bytes(64), b"\xff" * 64, bytes(HEAD) + self.tables[HEAD:]):
            self.assertEqual(self.start(IMAGE + behind, HOME_ROM), (STARTS, IMAGE + behind))

    def test_the_number_of_the_camera_model_decides_nothing(self):
        for model in (0, MODEL + 1, 0xFFFFFFFF):
            word = struct.pack("<I", model)
            self.assertEqual(self.start(IMAGE + self.tables, ROM + word)[0], STARTS)
            self.assertEqual(self.start(IMAGE + self.tables, HOME_ROM + word)[0], STARTS)

    def test_the_right_one_of_several_tables(self):
        others = [(dataclasses.replace(FIRMWARE, **c), {**DIFFERENCES, "canon_a": 99}) for c in (
            {"loader_crc32": FIRMWARE.loader_crc32 ^ 1}, {"program_crc32": FIRMWARE.program_crc32 ^ 1})]
        for rows in ([*others, (FIRMWARE, DIFFERENCES)], [(FIRMWARE, DIFFERENCES), *others]):
            cause, after = self.start(IMAGE + tables(rows))
            self.assertEqual((cause, after[: len(IMAGE)]), (STARTS, ft.add(IMAGE, WHERE, DIFFERENCES)))

    def test_a_firmware_with_the_same_numbers(self):
        block = tables([(FIRMWARE, dict.fromkeys(DIFFERENCES, 0))])
        self.assertEqual(struct.unpack_from("<2I", block, 12), (0, 0))
        self.assertEqual(self.start(IMAGE + block), (STARTS, IMAGE + block))

    def test_another_firmware_or_boot_loader(self):
        def changed(place, rom=ROM):
            """The ROM with one other byte."""
            rom = bytearray(rom)
            rom[place] ^= 0x10
            return bytes(rom)
        for place in (LOADER_BYTES, len(ROM) - 1):
            self.assert_refused(CAUSE["UNKNOWN"], IMAGE + self.tables, changed(place))
        for place in (0, LOADER_BYTES - 1):
            self.assert_refused(CAUSE["LOADER_UNKNOWN"], IMAGE + self.tables, changed(place))
        same_sum = bytearray(ROM)
        same_sum[LOADER_BYTES : LOADER_BYTES + 8] = ROM[LOADER_BYTES + 4 : LOADER_BYTES + 8] + ROM[LOADER_BYTES : LOADER_BYTES + 4]
        self.assert_refused(CAUSE["CHECK_FAILED"], IMAGE + self.tables, bytes(same_sum))

    def test_one_changed_byte_anywhere_in_the_file(self):
        data = IMAGE + self.tables
        for place in range(len(IMAGE) + self.size):
            behind = place - len(IMAGE)
            if place < START_BYTES:
                wanted = {STOPS}
            elif behind < 0:
                wanted = {DAMAGED} if behind < -4 else {STARTS}  # the last word is not for the camera (image_format.py)
            elif behind in range(4, 8):
                wanted = {OTHER_IMAGE}  # another format
            else:
                wanted = {DAMAGED if behind < self.list_bytes else CAUSE["TABLE_DAMAGED"]}
            changed = bytearray(data)
            changed[place] ^= 1 << place % 8
            with self.subTest(place=place):
                cause, after = self.start(bytes(changed))
                self.assertIn(cause, wanted)
                if cause != STARTS:
                    self.assertEqual(after, bytes(changed))
                if behind < 0:  # the image is checked on its home firmware too
                    self.assertEqual(self.start(bytes(changed), HOME_ROM), (cause, bytes(changed)))

    def test_a_file_that_was_cut_off(self):
        data = IMAGE + self.tables
        for length in range(4, len(IMAGE) + self.size, 4):
            cut = data[:length] + bytes(len(data) - length)
            behind = length - len(IMAGE)
            wanted = (STOPS if length < START_BYTES else DAMAGED if behind < -4 else CAUSE["TABLES_MISSING"] if behind <= 0 else
                      OTHER_IMAGE if behind == 4 else DAMAGED if behind < self.list_bytes else CAUSE["TABLE_DAMAGED"])
            with self.subTest(length=length):
                self.assert_refused(wanted, cut)

    def test_a_table_that_is_not_for_this_camera_may_be_damaged(self):
        other = dataclasses.replace(FIRMWARE, program_crc32=1)
        block = bytearray(tables([(other, DIFFERENCES), (FIRMWARE, DIFFERENCES)]))
        block[HEAD + 2 * ROW + 3 * 4] ^= 1
        self.assertEqual(self.start(IMAGE + bytes(block))[0], STARTS)

    def test_tables_of_another_image(self):
        other = ft.with_checksums(linked(HOME_ROM, seed=9), START_BYTES)  # same length, another build
        self.assert_refused(OTHER_IMAGE, other + self.tables)
        self.assert_refused(DAMAGED, IMAGE + b"ABCD" * 64)  # no tables at all

    def test_a_list_that_contradicts_itself_with_the_right_checksum(self):
        self.assertEqual(self.start(IMAGE + with_list_checksum(self.tables))[0], STARTS)
        first, words = HEAD + ROW, len(IMAGE) // 4  # first: the list of places
        header = ((4, 5), (8, 0), (12, 2), (16, 0), (16, 3), (16, 0x1001), (20, self.size - 4), (20, self.size + 4))
        places = ((first, 3 << 12), (first + 4, 2 << 12), (first + 4, 1 << 12), (first + 8, 25 << 12 | 2),
                  (first + 8, words - 2 << 12), (first + 8, words << 12), (first + 8, 0xFFFFF000))
        for place, value in header + places:
            with self.subTest(place=place, value=value):
                block = bytearray(self.tables + bytes(2048))
                struct.pack_into("<I", block, place, value)
                self.assert_refused(OTHER_IMAGE, IMAGE + with_list_checksum(bytes(block)))
        most = (ft.MOST_BYTES - HEAD - ROW) // 4  # places of a list that is just not too long
        for place, value in ((8, 33), (12, ft.MOST_BYTES), (12, most + 1)):  # too long to be read
            block = bytearray(self.tables + bytes(ft.MOST_BYTES + 64))
            struct.pack_into("<I", block, place, value)
            self.assert_refused(DAMAGED, IMAGE + with_list_checksum(bytes(block)))
        for names, wanted in ((0, OTHER_IMAGE), (1, OTHER_IMAGE)):  # the second one is longer than all may be
            block = bytearray(self.tables + bytes(ft.MOST_BYTES + 64))
            struct.pack_into("<4I", block, 8, 1, most, names, ft.MOST_BYTES + 4 * names)
            self.assert_refused(wanted, IMAGE + with_list_checksum(bytes(block)))

    def test_two_tables_for_one_camera(self):
        with self.assertRaisesRegex(ValueError, "two tables"):
            tables([(FIRMWARE, DIFFERENCES)] * 2)
        twin = dataclasses.replace(FIRMWARE, loader_crc32=0)
        block = bytearray(tables([(FIRMWARE, DIFFERENCES), (twin, DIFFERENCES)]))
        struct.pack_into("<I", block, HEAD + ROW + 16, FIRMWARE.loader_crc32)
        self.assert_refused(DAMAGED, IMAGE + with_list_checksum(bytes(block)))


class StartCode(unittest.TestCase):
    """Both handoff.S: the checks come first, and the way back to Canon has its message."""

    def test_both_check_the_file_first_and_fall_back_to_canon(self):
        blocks = []
        for path in HANDOFFS:
            text = code_of(path)
            parts = re.findall(r"\.ifdef FW_FIRMWARE_TABLES\n(.*?)\.endif\n", text, re.S)
            blocks.append(parts)
            self.assertIn(f"\n.equ FW_START_PART_DAMAGED, {STOPS}\n", text)
            self.assertIn(f"\n.equ FW_CHECK_FAILED, {CAUSE['CHECK_FAILED']}\n", text)
            before, after = text.split(parts[0])
            self.assertTrue(before.endswith("check_image:\n cpsid if\n adr r8, _start\n.ifdef FW_FIRMWARE_TABLES\n"))
            self.assertTrue(after.startswith(".endif\n bne canon_start\n"))
            self.assertLess(after.index("blx startup_from_camera"), after.index("ldr r1, =_resident_start\n ldr r2"))
        self.assertEqual(*blocks)
        start, compared, message, facts = blocks[0]
        start = start.split(".else\n")[0]
        self.assertTrue(start.endswith(" blx firmware_start\n mov sp, r9\n mov r10, r0\n cmp r10, #FW_START_PART_DAMAGED\n beq stage0_fail\n cmp r10, #0\n"))
        self.assertIsNone(re.search(r"^ (?:str|stm|push)", start, re.M), "the start code writes nothing here")
        self.assertEqual(compared, " mov r10, #FW_CHECK_FAILED\n")
        self.assertIn(" mov r0, r10\n mov r1, r11\n mov r2, r8\n ldr r3, =image_facts\n blx start_message\n mov sp, r9\n bic r0, r11, #1\n",
                      message)
        self.assertTrue(facts.endswith(" FW_HOME_FIRMWARE, FW_HOME_SUM, FW_CAMERA_MODEL, FW_CAMERA_MODEL_PLACE\n"
                                       ".word FW_MAIN_START-FW_ROM_BASE, _image_bytes, 0, 0\n"))

    def test_lines_for_the_assembler(self):
        self.assertIn(f"FW_HOME_FIRMWARE, 0x20201\n.equ FW_HOME_SUM, {MANIFEST['signature']:#x}\n", ft.assembler_lines(MANIFEST))
        self.assertEqual(ft.version_word("0.32"), 0x20)
        model, address = ft.camera_model()
        self.assertIn(f"FW_CAMERA_MODEL, {model:#x}\n.equ FW_CAMERA_MODEL_PLACE, {address - 0xE0000000:#x}\n", ft.assembler_lines(MANIFEST))


class Tables(unittest.TestCase):
    """What the builder makes: the tables, the places from the linker's list, and what it refuses."""

    def test_the_file_with_tables_still_passes_the_image_check(self):
        image_format.inspect_image(IMAGE)
        for count in range(9):
            where = {4 * n: f"canon_{n}" for n in range(count)}
            data = IMAGE + tables([(FIRMWARE, {s: 1 for s in where.values()})], where=where)
            self.assertEqual(image_format.inspect_image(data)["bytes"], len(data))

    def test_a_number_that_is_the_same_everywhere_takes_no_space(self):
        self.assertEqual(struct.unpack_from("<6I", tables()), (ft.MAGIC, ft.FORMAT, 1, 3, 2, HEAD + ROW + 3 * 4 + 2 * 4))

    def test_too_many_or_too_large(self):
        for where, rows in (
            (WHERE, []), (WHERE, [(dataclasses.replace(FIRMWARE, loader_crc32=n), DIFFERENCES) for n in range(33)]),
            ({4 * n: f"canon_{n}" for n in range(4097)}, [(FIRMWARE, {f"canon_{n}": 1 for n in range(4097)})]),
            ({4 * n: "canon_a" for n in range(ft.MOST_BYTES // 4)}, [(FIRMWARE, DIFFERENCES)])):
            with self.assertRaisesRegex(ValueError, "too many or too large"):
                tables(rows, where=where)

    SYMBOLS = {"_start": 0x800000, "_resident_load_offset": 0x100, "_resident_start": 0x200000, "_resident_data_end": 0x200100,
               "_reserved_end": 0x200400, "_image_bytes": 0x208, "mine": 0x200010}
    NUMBERS = {"canon_a": 0xE0001001, "canon_code_e0001000": 0xE0001000}

    def places(self, *lines):
        """The places from these lines of the linker's list."""
        text = "Relocation section '.rel.text' at offset 0x34 contains 2 entries:\n Offset  Info  Type  Sym. Value  Symbol's Name\n"
        return ft.places(text + "\n".join(lines), self.SYMBOLS, self.NUMBERS)

    def test_places_from_the_linkers_list(self):
        self.assertEqual(self.places(
            "00200008  00000102 R_ARM_ABS32  e0001001 canon_a", "00800010  00000102 R_ARM_ABS32  e0001000 canon_code_e0001000",
            "00200000  00000102 R_ARM_ABS32  00200010 mine", "00800020  00000102 R_ARM_ABS32  00200200 .bss",
            "00800024  00000102 R_ARM_ABS32  00000208 _image_bytes", "00200030  0000010a R_ARM_THM_CALL  00200010 mine"),
            {0x10: "canon_code_e0001000", 0x20: ft.RESIDENT_BASE, 0x100: ft.RESIDENT_BASE, 0x108: "canon_a"})

    def test_numbers_that_a_table_cannot_change_are_refused(self):
        for text, line in (
            ("inside an instruction", "00200008  0000012f R_ARM_THM_MOVW_AB e0001001 canon_a"),
            ("inside an instruction", "00200008  0000012f R_ARM_THM_MOVT_ABS 00200010 mine"),
            ("inside an instruction", "00200008  0000010a R_ARM_THM_CALL e0001001 canon_a"),
            ("has no number", "00200008  00000102 R_ARM_ABS32  00000000 canon_other"),
            ("no whole word", "0020000a  00000102 R_ARM_ABS32  e0001001 canon_a"),
            ("no whole word", "00200200  00000102 R_ARM_ABS32  e0001001 canon_a")):
            with self.subTest(line=line), self.assertRaisesRegex(ValueError, text):
                self.places(line)

    def check_hooks(self, va, page=None, length=8, tables=4):
        """check_hooks for one invented jump that lies at va on another firmware."""
        name = canon_names.Name("X", "place", "0xE0E00010", "")
        values = {name.symbol: va, "canon_code_e0e00000": va & ~4095 if page is None else page}
        with mock.patch.object(canon_names, "named", return_value=name):
            return ft.check_hooks([{"va": "0xE0E00010", "length": length, "destination": "x"}], values, {"tables": tables})

    def test_two_pages_with_a_jump_have_to_be_two_pages_there_too(self):
        names = [canon_names.Name(n, "place", home, "") for n, home in (("X", "0xE0E00010"), ("Y", "0xE0E01010"), ("Z", "0xE0E00020"))]
        hooks = [{"va": n.home, "length": 8, "destination": "x"} for n in names]
        check = lambda x, y, z: ft.check_hooks(hooks, {
            "canon_x": x, "canon_y": y, "canon_z": z, "canon_code_e0e00000": x & ~4095, "canon_code_e0e01000": y & ~4095}, {"tables": 4})
        with mock.patch.object(canon_names, "named", side_effect=lambda va: next(n for n in names if n.number == va)):
            self.assertIsNone(check(0xE0D00020, 0xE0D02020, 0xE0D00040), "two jumps of one page")
            self.assertIn("two pages of 2.2.1 with a jump are one page there, 0xe0d00000", check(0xE0D00020, 0xE0D00060, 0xE0D00040))

    def test_a_jump_that_does_not_fit_on_a_firmware(self):
        self.assertIsNone(self.check_hooks(0xE0D00020))
        self.assertIsNone(self.check_hooks(0xE0D00022, length=10))
        self.assertIn("another page", self.check_hooks(0xE0D00020, page=0xE0D01000))
        self.assertIn("over the end", self.check_hooks(0xE0D00FFC))
        self.assertIn("needs 10 bytes", self.check_hooks(0xE0D00022))
        self.assertIn("more page tables", self.check_hooks(0xE0D00020, tables=0))


class Attach(unittest.TestCase):
    """The proof at each build, with a linker made of Python."""
    SYMBOLS = {"_start": 0x800000, "firmware_start": 0x800010, "start_message": 0x800020, "_resident_load_offset": START_BYTES,
               "_resident_start": 0x200000, "_resident_data_end": 0x200100, "_reserved_end": 0x200400, "_image_bytes": len(IMAGE)}
    HOME = {"canon_a": 0x100, ft.RESIDENT_BASE: 0x200000}

    def attach(self, choice, wrong=0, symbols=None, raw=RAW):
        """A whole attach. wrong: the linker's image differs by this from what the table gives."""
        def run(tool, *argv):
            """In place of the tools of the compiler."""
            if tool == "readelf":
                return "00800008  00000102 R_ARM_ABS32  00000100 canon_a\n"
            if tool == "objcopy":
                Path(argv[-1]).write_bytes(ft.add(raw, {8: "canon_a"}, {"canon_a": 0x10 + wrong}))
            return ""

        def numbers(texts, code):
            """In place of the numbers of a real firmware."""
            return {**self.HOME, "canon_a": 0x110} if "A" in texts else {ft.RESIDENT_BASE: 0x200000}

        with tempfile.TemporaryDirectory() as tmp, mock.patch.object(ft, "home_numbers", return_value=self.HOME), \
                mock.patch.object(ft, "numbers", side_effect=numbers), mock.patch.object(ft, "validate_layout"):
            return ft.attach(run, Path(tmp), [], "", raw, symbols or self.SYMBOLS, choice, MANIFEST, [], {})

    def choice(self, *numbers):
        """A choice of invented firmwares, one for each set of numbers."""
        names = {n: canon_names.NAMES[n].home for n in ft.IN_FIRMWARE_JSON.values()}
        return ft.Choice(None, {}, [invented(firmware=f"1.2.{i}", program_crc32=i, numbers={**names, **more})
                                    for i, more in enumerate(numbers)])

    def test_the_tables_follow_the_image(self):
        choice = self.choice({"A": ""}, {})
        data = self.attach(choice)
        self.assertEqual(data, IMAGE + tables([(choice.chosen[0], {"canon_a": 0x10})], where={8: "canon_a"}))
        self.assertEqual(choice.record()["starts_on"], [ft.HOME, "1.2.0"])
        self.assertEqual(choice.left_out, {"1.2.1": "no number for canon_a"})

    def test_a_table_that_does_not_give_the_linked_image_stops_the_build(self):
        with self.assertRaisesRegex(ValueError, "do not give the image that the linker makes"):
            self.attach(self.choice({"A": ""}), wrong=4)

    def test_without_any_table_the_build_says_what_to_do(self):
        with self.assertRaisesRegex(ValueError, "build with --firmware 2.2.1.*no number for canon_a"):
            self.attach(self.choice({}))

    def test_the_c_code_has_to_lie_in_the_start_part(self):
        for name in ("firmware_start", "start_message"):
            with self.assertRaisesRegex(ValueError, name + " outside the start part"):
                self.attach(self.choice({"A": ""}), symbols={**self.SYMBOLS, name: 0x200000})

    def test_the_file_ends_before_the_memory_of_the_message(self):
        header = (SRC / "start_message.h").read_text()
        memory = int(re.search(r"START_MESSAGE_MEMORY (0x\w+?)u", header)[1], 16)
        self.assertEqual(memory - MANIFEST["autoexec_base"], ft.MESSAGE_MEMORY)
        with self.assertRaisesRegex(ValueError, "memory of the start message"):
            self.attach(self.choice({"A": ""}), raw=linked(HOME_ROM, size=ft.MESSAGE_MEMORY - 8))


class NumbersWithoutAName(unittest.TestCase):
    """A number that could be an address of Canon must have a name."""
    ASSEMBLER = {"suffix": ".S", "more": ("-x", "assembler-with-cpp")}

    def check(self, source, manifest=None, hooks=(), made="1", include="", suffix=".c", more=()):
        """check_numbers on an invented source and on files that a build would make."""
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp).resolve() / "out"
            out.mkdir()
            (out / "made.h").write_text(f"static const unsigned made = {made};\n")
            (out / "made.inc").write_text(include)
            code = Path(tmp).resolve() / f"a{suffix}"
            code.write_text(('#include "made.h"\n/* 0xE0888888 */\n' if suffix == ".c" else "") + source)
            argv = [find_host_cc(), *more, "-c", "-I", str(out), str(code), "-o", str(out / "a.o")]
            ft.check_numbers([{"argv": argv}], out, {"user_start": 0x1A0000, **(manifest or {})}, list(hooks))

    def test_only_the_linked_distance_to_a_piece_is_allowed(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            path = out / "startup-facts.inc"
            path.write_text(".word canon_code_e0100000 - 0xe0000000 + 0x0, 0x12344, 0x400\n")
            ft.check_numbers([], out, MANIFEST, [], (0x12344,))
            with self.assertRaisesRegex(ValueError, "differs from the linked image"):
                ft.check_numbers([], out, MANIFEST, [], (0x12348,))
            for field in ("canon_code_e0100000", "0x400"):
                with mock.patch.object(Path, "read_text", return_value=path.read_text().replace(field, "0xe0123456")):
                    with self.assertRaisesRegex(ValueError, "without a name"):
                        ft.check_numbers([], out, MANIFEST, [], (0x12344,))

    def test_names_and_other_sizes_pass(self):
        self.check("unsigned a = 0x100u, b = 4095, c = 0x90000000u, d = 0x1A0000u;\n")
        self.check("extern unsigned char canon_x[];\nunsigned *a = (unsigned *)canon_x;\n")
        self.check("ldr r0, =canon_x @ 0xE0123457\n", **self.ASSEMBLER)
        self.check("", include=".equ AUDIO_PCM_BYTES, 74560\n.equ FW_HOME_FIRMWARE, 0x20201\n")  # nothing of Canon
        with mock.patch.object(ft, "MADE_SAMPLES", {"made.h"}):  # samples of a tone in a file that the build made
            self.check("", made="74560u")
        with mock.patch.object(ft, "CALCULATED", {"a.c"}):  # tables of a file that only calculates
            self.check("unsigned a = 74564;\n")
        for name in ft.CALCULATED:
            text = (ROOT / "src/experimental/video_tools/src" / name).read_text()
            self.assertIn("Only calculation: no hardware, nothing of Canon's is read or called.", text)
            self.assertNotRegex(text, r"\bCANON_|_canon\.h")

    def test_a_number_that_can_be_an_address_is_refused(self):
        for number in ("0xE0123459u", "0xe0123456", "0xdffc4000", "0x12344", "74564"):
            with self.subTest(number=number), self.assertRaisesRegex(ValueError, r"without a name.*\(a.c\)"):
                self.check(f"unsigned a = {number};\n")
        for number in ("0xE0999999", "0x12344"):
            with self.assertRaisesRegex(ValueError, r"without a name.*\(made.h\)"):
                self.check("", made=number + "u")
            with self.assertRaisesRegex(ValueError, r"without a name.*\(made.inc\)"):
                self.check("", include=f".equ made, {number}\n")
        with mock.patch.object(ft, "MADE_SAMPLES", {"made.h"}), self.assertRaisesRegex(ValueError, r"without a name.*\(made.h\)"):
            self.check("", made="0xE0999999u")
        with mock.patch.object(ft, "CALCULATED", {"a.c"}), self.assertRaisesRegex(ValueError, r"without a name.*\(a.c\)"):
            self.check("unsigned a = 0xE0999999u;\n")
        with self.assertRaisesRegex(ValueError, r"without a name.*\(a.S\)"):
            self.check("ldr r0, =0x12344\n", **self.ASSEMBLER)
        with self.assertRaisesRegex(ValueError, "firmware.json"):
            self.check("", {"audio": {"slot": [0x12344]}})
        with self.assertRaisesRegex(ValueError, "hook x"):
            self.check("", hooks=[{"va": "0xe0123500", "destination": "x"}])

    def test_an_empty_source_is_no_proof(self):
        with self.assertRaisesRegex(RuntimeError, "no source to check"):
            self.check("", **self.ASSEMBLER)


class Files(unittest.TestCase):
    """The files of the firmwares, boot loaders and the camera: what is in them, and what is refused."""

    def setUp(self):
        """Invented folders, so that the real files stay as they are."""
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        for name in ("FIRMWARE_DIR", "LOADER_DIR", "CAMERA_DIR"):
            folder = Path(tmp.name) / name
            shutil.copytree(getattr(ft, name), folder)
            patch = mock.patch.object(ft, name, folder)
            patch.start()
            self.addCleanup(patch.stop)
        self.firmware, self.loader = ft.FIRMWARE_DIR / ft.CAMERA, ft.LOADER_DIR / ft.CAMERA
        self.some = sorted(self.firmware.glob("*.json"))[0]

    def new(self, path, like, **changes):
        """A file with this content and the right checksum."""
        path.write_text(json.dumps({**json.loads(like.read_text()), **changes}))
        ft.write_file(path)

    def test_the_files_of_the_repository(self):
        found = ft.known()
        self.assertEqual({f.firmware for f in found}, {p.stem for p in self.firmware.glob("*.json")})
        self.assertEqual(len({(f.numbers["FIRMWARE_SUM"], f.loader_crc32) for f in found}), len(found))
        for f in found:
            with self.subTest(firmware=f.title):
                number = lambda name: int(f.numbers[name], 16)
                # Every region of a build without the crop, but for those of a video tool that does not work there yet
                compared = lambda names: {no_dump.key(e) for e in no_dump.regions(no_dump.TARGET_CONTRACT, no_dump.XPAN_TARGET_CONTRACT, names)}
                no_crop = tuple(name for name in no_dump.EXTRAS if name != "crop_ratio")
                missing = {"marker_lines": "markers"}
                missing = {missing.get(option, option) for option in f.not_yet} - {"record_indicator", "screenshot", "shutter_count"}
                self.assertEqual(set(f.code), compared(tuple(name for name in no_crop if name not in missing)))
                self.assertEqual(set(no_dump.load_checksums()) - compared(no_crop), {
                    key for name in ("crop_resources", "crop_ratio_code_fingerprints")
                    for key in no_dump.described()[no_dump.GROUPS[name][0]]
                })
                self.assertEqual(number("OBJECTS_START"), number("FREE_MEMORY_START") + number("FREE_MEMORY_BYTES"))
                self.assertGreaterEqual(number("RESIDENT_BASE"), number("FREE_MEMORY_START") + 8)
                self.assertEqual(number("RESIDENT_BASE") % 0x4000, MANIFEST["resident_base"] % 0x4000)
        for key, name in ft.IN_FIRMWARE_JSON.items():
            self.assertEqual(MANIFEST[key], canon_names.NAMES[name].number, name)

    def test_the_files_say_what_each_number_is_and_are_up_to_date(self):
        """If this fails: python3 tools/firmware_tables.py"""
        for path in ft.files():
            with self.subTest(path=path.name):
                text = path.read_text(encoding="utf-8")
                self.assertEqual(text, ft.file_text(json.loads(text)))
                data = json.loads(text)
                self.assertTrue(all(row["what"] for row in data.get("numbers", {}).values()))
                self.assertTrue(all(row["purpose"] for group in data.get("code", {}).values() for row in group.values()))
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(ft.main(["--check"]), 0)

    def test_the_tool_writes_a_text_again_but_never_a_number(self):
        before = self.some.read_text(encoding="utf-8")
        name = next(iter(json.loads(before)["numbers"]))
        with contextlib.redirect_stdout(io.StringIO()) as said:
            data = json.loads(before)
            data["numbers"][name]["what"] = "an older text"
            self.some.write_text(json.dumps({**data, "crc32": ft.content_crc32(data)}))
            self.assertEqual(ft.main(["--check"]), 1)
            self.assertEqual(ft.main([]), 0)
            self.assertEqual(self.some.read_text(encoding="utf-8"), before)
            data["numbers"][name]["number"] = "0x0000A000"  # a slip of the hand
            self.some.write_text(json.dumps(data))
            for arguments in ([], ["--check"], ["--check", str(self.some)]):
                with self.assertRaisesRegex(ValueError, "does not fit its checksum"):
                    ft.main(arguments)
        self.assertIn(f"{self.some.name} is NOT up to date", said.getvalue())

    def test_a_file_that_does_not_fit_stays_as_it_is_and_gets_no_checksum(self):
        good = self.some.read_text(encoding="utf-8")
        for message, change in (
                ("a name stands there twice", lambda d: d["code"]["screenshot"].update(
                    startup_4k={"address": "0xE0100004", "checksum": "0x00000001"})),
                ("8 capital hex digits", lambda d: d["code"]["every image"]["startup_4k"].update(checksum="0x112345678")),
                ("not in canon_names.tsv", lambda d: d["numbers"].update(NOBODYS={"number": "0x0000A000"}))):
            data = json.loads(good)
            change(data)
            self.some.write_text(json.dumps(data))
            before = self.some.read_bytes()
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                ft.main([str(self.some)])
            self.assertEqual(self.some.read_bytes(), before)

    def test_a_missing_field_is_named_and_nothing_is_written(self):
        """Each time a good file with an old text stands in front of the bad one: it must not be written either."""
        good, camera, loader = self.some.read_text(encoding="utf-8"), ft.CAMERA_DIR / f"{ft.CAMERA}.json", min(self.loader.glob("*.json"))
        name = next(iter(json.loads(good)["numbers"]))
        first = max(self.loader.glob("*.json"))
        first.write_text(json.dumps({**json.loads(first.read_text(encoding="utf-8")), "about": "an older text"}))
        for path, message, change in (
                (self.some, "program_crc32 is missing", lambda d: d.pop("program_crc32")),
                (self.some, "not_yet is missing", lambda d: d.pop("not_yet")),
                (self.some, "code is missing", lambda d: d.pop("code")),
                (self.some, "firmware is missing", lambda d: d.pop("firmware")),
                (self.some, "firmware is missing",
                 lambda d: [d.pop(k) for k in ("firmware", "boot_loader", "started_on_camera", "not_yet")]),
                (self.some, f"numbers: {name}: number is missing", lambda d: d["numbers"][name].pop("number")),
                (self.some, f"numbers: {name}: number is missing", lambda d: d["numbers"].update({name: "0x0000A000"})),
                (self.some, f"numbers: {name}: number has the wrong form", lambda d: d["numbers"][name].update(number=5)),
                (self.some, "numbers has the wrong form", lambda d: d.update(numbers=[])),
                (self.some, "code: every image: startup_4k: checksum is missing",
                 lambda d: d["code"]["every image"]["startup_4k"].pop("checksum")),
                (loader, "numbers is missing", lambda d: d.pop("numbers")),
                (camera, "model_address is missing", lambda d: d.pop("model_address")),
                (camera, "numbers has the wrong form", lambda d: d.update(numbers=None))):
            whole = path.read_text(encoding="utf-8")
            data = json.loads(whole)
            change(data)
            path.write_text(json.dumps(data))
            before = {p: p.read_bytes() for p in ft.files()}
            with self.subTest(file=path.name, message=message):
                with self.assertRaisesRegex(ValueError, re.escape(path.name) + ": the field .*" + re.escape(message)):
                    ft.main([str(first), str(path)])
                self.assertEqual({p: p.read_bytes() for p in ft.files()}, before)
            path.write_text(json.dumps({**data, "crc32": ft.content_crc32(data)}))  # nor does the right checksum help
            with self.subTest(file=path.name, message=message, checksum="right"), self.assertRaisesRegex(ValueError, "the field "):
                ft.main(["--check", str(path)])
            path.write_text(whole, encoding="utf-8")

    def test_a_damaged_second_file_leaves_the_first_as_it_is(self):
        first, second = max(self.loader.glob("*.json")), self.some
        for damage in ("{", "[]", "5", second.read_text(encoding="utf-8")[:-40]):
            first.write_text(json.dumps({**json.loads(first.read_text(encoding="utf-8")), "about": "an older text"}))
            second.write_text(damage)
            before = {p: p.read_bytes() for p in ft.files()}
            with self.subTest(damage=damage[:5]), self.assertRaisesRegex(ValueError, re.escape(second.name) + ": damaged"):
                ft.main([str(first), str(second)])
            self.assertEqual({p: p.read_bytes() for p in ft.files()}, before)

    def test_a_file_that_cannot_be_checked_with_the_others_is_refused(self):
        """One outside the folders, and one of another camera whose boot loader has no file."""
        outside, other = self.firmware.parent / self.some.name, ft.FIRMWARE_DIR / "r99" / self.some.name
        for path, message in ((outside, "not in config/firmware/CAMERA"), (other, "boot loader has no file")):
            path.parent.mkdir(exist_ok=True)
            path.write_text(json.dumps({**json.loads(self.some.read_text(encoding="utf-8")), "boot_loader": "9.9"}))
            before = path.read_bytes()
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, message):
                ft.main([str(path)])
            self.assertEqual(path.read_bytes(), before)
            path.unlink()

    def test_a_copy_under_another_version_is_refused(self):
        """Nothing in it is wrong but the version, so only the comparison with the other files finds it."""
        for folder, field in ((self.firmware, "firmware"), (self.loader, "boot_loader")):
            some, copy = min(folder.glob("*.json")), folder / "9.8.json"
            text = json.dumps({**json.loads(some.read_text(encoding="utf-8")), field: "9.8"})
            copy.write_text(text)
            self.new(self.some, self.some, boot_loader="any")  # meets each boot loader
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "one is a copy") as refused:
                ft.main([str(copy)])
            for name in (some.stem, "9.8"):
                self.assertIn(name, str(refused.exception))
            self.assertEqual(copy.read_text(), text)
            copy.unlink()

    def test_a_part_of_a_version_has_two_digits(self):
        """The largest number still works, one more does not."""
        numbers = {**json.loads(self.some.read_text(encoding="utf-8"))["numbers"], "FIRMWARE_SUM": {"number": "0x00012345"}}
        self.new(self.firmware / "2.2.99.json", self.some, firmware="2.2.99", program_crc32="0x00000001", numbers=numbers)
        self.assertIn("2.2.99", {f.firmware for f in ft.known()})
        for folder, field in ((self.firmware, "firmware"), (self.loader, "boot_loader")):
            path = folder / "2.100.json"
            text = json.dumps({**json.loads(min(folder.glob("*.json")).read_text(encoding="utf-8")), field: "2.100"})
            path.write_text(text)
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "2.100.json: a part of a version is 99 at most"):
                ft.main([str(path)])
            self.assertEqual(path.read_text(), text)
            path.unlink()

    def test_without_any_boot_loader_file_nothing_is_written(self):
        self.new(self.some, self.some, boot_loader="any")
        for path in self.firmware.glob("*.json"):
            if path != self.some:
                path.unlink()
        for path in self.loader.glob("*.json"):
            path.unlink()
        before = self.some.read_bytes()
        with self.assertRaisesRegex(ValueError, "no file of a boot loader"):
            ft.main([str(self.some)])
        self.assertEqual(self.some.read_bytes(), before)

    def test_a_new_firmware_is_one_new_file(self):
        """An invented firmware: its file is put into the folder and nothing else is touched. The builder's option, its
        choice of firmwares and what it says all have it."""
        numbers = {**json.loads(self.some.read_text())["numbers"], "FIRMWARE_SUM": {"number": "0x00012345"}}
        self.new(self.firmware / "9.8.7.json", self.some, firmware="9.8.7", program_crc32="0x00000001", boot_loader="any", numbers=numbers)
        self.assertEqual(ft.firmwares()[0], "9.8.7")
        self.assertEqual([f.title for f in ft.known() if f.firmware == "9.8.7"],
                         [f"9.8.7 with boot loader {p.stem}" for p in sorted(self.loader.glob("*.json"), reverse=True)])
        self.assertIn("9.8.7", ft.Choice(None, {}).record()["starts_on"])
        self.assertEqual(ft.Choice("9.8.7", {}).record()["starts_on"], [ft.HOME, "9.8.7"])
        self.assertEqual(build_mod.build_parser().parse_args(["--firmware", "9.8.7", "--toolchain", "t", "--output", "o"]).firmware, "9.8.7")
        self.assertIn("update to 9.8.7 brings no boot loader", ft.message(ft.Choice("9.8.7", {}).record()))
        self.assertIn("Nobody has tried 9.8.7 yet", ft.message(ft.Choice("9.8.7", {}).record()))

    def test_a_new_boot_loader_is_one_new_file(self):
        self.new(self.loader / "9.9.json", next(self.loader.glob("*.json")), boot_loader="9.9", program_crc32="0x00000002")
        self.new(self.some, self.some, boot_loader="any")
        self.assertIn("9.9", {f.boot_loader for f in ft.known()})

    def test_the_files_of_another_camera_lie_in_their_own_folder(self):
        before = ft.known()
        (ft.FIRMWARE_DIR / "r99").mkdir()
        shutil.copy(self.some, ft.FIRMWARE_DIR / "r99" / "1.0.0.json")
        self.assertEqual(ft.known(), before)

    def test_the_addresses_of_the_r6_come_into_no_build(self):
        """They are for a port. The builder stops at one in its own folder, and does not read those that lie in the folder of the R6."""
        before = [ft.Choice(None, {}).record(), ft.camera_model(), ft.known()]
        lists = [folder / "r6" / name for folder, name in ((ft.FIRMWARE_DIR, "1.9.0.json"), (ft.LOADER_DIR, "0.21.json"))]
        for path in lists:
            copy = path.parent.parent / ft.CAMERA / "9.9.json"
            copy.write_text(json.dumps({**json.loads(path.read_text(encoding="utf-8")), ft.STATUS: "addresses only"}), encoding="utf-8")
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "only a list of addresses for a port to another camera"):
                ft.Choice(None, {})
            copy.unlink()
        for path in (*lists, ft.CAMERA_DIR / "r6.json"):
            path.write_text("{")
        self.assertEqual([ft.Choice(None, {}).record(), ft.camera_model(), ft.known()], before)
        with self.assertRaisesRegex(ValueError, "no numbers for r6; there are numbers for 2.2.1"):
            ft.Choice("r6", {})

    def test_a_complete_list_without_camif_prepare_becomes_a_file_as_those_of_the_r5(self):
        """The way of the porting page: fill in, take out what stays open and the field status, then this tool with a dump. An invented one.
        Not tried here: CAMIF_PREPARE, which needs another kind and a number in the files of the R5 first. It is left out of the list."""
        zeros, before = bytes(len(ft.ROM)), ft.known()
        paths = [ft.FIRMWARE_DIR / "r6" / "1.9.0.json", ft.LOADER_DIR / "r6" / "0.21.json", ft.CAMERA_DIR / "r6.json"]
        rom = bytearray(zeros)
        rom[ft.PROGRAM - 4 : ft.PROGRAM] = b"boot"
        firmware = json.loads(paths[0].read_text(encoding="utf-8"))
        for hook in no_dump.all_hooks():
            name = canon_names.named(int(hook["va"], 16))
            if name and firmware["numbers"].get(name.name, {}).get("number", "OPEN") != "OPEN":
                at = int(firmware["numbers"][name.name]["number"], 16) - ft.ROM.start
                rom[at : at + hook["length"]] = bytes.fromhex(hook["original_hex"])
        sums = (rom[ft.PROGRAM : ft.PROGRAM + ft.SUMMED], rom[: ft.PROGRAM], b"")
        for path, part in zip(paths, sums):
            data = {**json.loads(path.read_text(encoding="utf-8")), ft.STATUS: "addresses only"}
            path.write_text(json.dumps(data), encoding="utf-8")
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "still with the field status"):
                ft.main([str(path)])
            del data[ft.STATUS]
            data.pop("why", None)
            if "numbers" in data:
                data["program_crc32"] = f"0x{zlib.crc32(part):08X}"
                bytes_there = {n.name: {"number": n.home} for n in canon_names.NAMES.values() if n.kind == "bytes"
                               and data["numbers"].get(n.name.replace("BYTES_", "HOOK_"), {}).get("number") != "OPEN"}  # the place of one hook is open too
                data["numbers"] = {name: row if row["number"] != "OPEN" else bytes_there[name] for name, row in data["numbers"].items()
                                   if name != "CAMIF_PREPARE" and (row["number"] != "OPEN" or name in bytes_there)}
                data["code"] = {group: {name: {**row, "checksum": "0x00000000"} for name, row in regions.items()
                                        if row["address"] != "OPEN" and name != "shutter_count_mechanical_english"}
                                for group, regions in data["code"].items()}
                for pages in data.get("more_code", {}).values():
                    for row in pages.values():
                        row["checksum"] = "0x00000000"
            else:
                data["model_address"] = f"0x{ft.camera_model()[1]:08X}"
            path.write_text(json.dumps(data), encoding="utf-8")
        dump = self.firmware.parent.parent / "dump.bin"
        dump.write_bytes(rom)
        with contextlib.redirect_stdout(io.StringIO()):
            ft.main([str(path) for path in paths])  # all three together: each of them needs the others
            for path in paths[:2]:
                ft.main(["--rom", str(dump), str(path)])
            self.assertEqual(ft.main(["--check"]), 0)
        found, = ft.known("r6")
        self.assertEqual((found.title, ft.camera_model("r6")[0]), ("1.9.0 with boot loader 0.21", 0x80000453))
        address, checksum = found.code[no_dump.key(next(r for r in no_dump.TARGET_CONTRACT["code_fingerprints"] if r["name"] == "startup_4k"))]
        at = address - ft.ROM.start
        self.assertEqual(checksum, no_dump.checksum(bytes(rom[at : at + 4096])))
        self.assertEqual(ft.known(), before, "the builder still takes the EOS R5 only")

    def test_a_changed_number_is_found_and_the_file_named(self):
        for path in (self.some, next(self.loader.glob("*.json"))):
            before = path.read_text()
            data = json.loads(before)
            name = next(iter(data["numbers"]))
            data["numbers"][name]["number"] = "0x0000A000"
            path.write_text(json.dumps(data))
            for call in (ft.known, lambda: ft.Choice(ft.ALL, {}), lambda: ft.Choice(self.some.stem, {})):
                with self.subTest(path=path.name), self.assertRaisesRegex(ValueError, re.escape(str(path)) + ".*does not fit its checksum"):
                    call()
            path.write_text(before)

    def damaged(self, path):
        """The file with one number changed, as damage would leave it."""
        data = json.loads(path.read_text(encoding="utf-8"))
        data["numbers"][next(iter(data["numbers"]))]["number"] = "0x0000A000"
        path.write_text(json.dumps(data))

    def test_a_damaged_file_stops_only_the_builds_that_need_it(self):
        """The file of one firmware: the image for all and the one for this firmware stop and name it, no other build does."""
        good = sorted(self.firmware.glob("*.json"))[1].stem
        self.damaged(self.some)
        refused = re.escape(str(self.some)) + ".*does not fit its checksum"
        for wanted in (None, ft.ALL, self.some.stem):
            with self.subTest(wanted=wanted), self.assertRaisesRegex(ValueError, refused):
                ft.Choice(wanted, {})
        for wanted, crop, starts in ((ft.HOME, False, [ft.HOME]), (good, False, [ft.HOME, good]), (ft.HOME, True, [ft.HOME]),
                                     (None, True, [ft.HOME]), (ft.ALL, True, [ft.HOME])):
            with self.subTest(wanted=wanted, crop=crop):
                self.assertEqual(ft.Choice(wanted, {}, crop=crop).record()["starts_on"], starts)
        with self.assertRaisesRegex(ValueError, "no numbers for 9.9.9; there are numbers for 2.2.1, "):
            ft.Choice("9.9.9", {})

    def test_a_damaged_boot_loader_file_stops_every_firmware_but_not_the_home_one(self):
        loader = min(self.loader.glob("*.json"))
        self.damaged(loader)
        for wanted in (None, *ft.firmwares()[1:]):
            with self.subTest(wanted=wanted), self.assertRaisesRegex(ValueError, re.escape(str(loader)) + ".*does not fit its checksum"):
                ft.Choice(wanted, {})
        for wanted, crop in ((ft.HOME, False), (ft.HOME, True), (None, True)):
            self.assertEqual(ft.Choice(wanted, {}, crop=crop).record()["starts_on"], [ft.HOME])

    def test_no_file_is_read_that_the_build_does_not_need(self):
        some, loaders = self.some.stem, {p.name for p in self.loader.glob("*.json")}
        every = {p.name for p in self.firmware.glob("*.json")} | loaders
        for wanted, crop, needed in ((ft.HOME, False, set()), (None, True, set()), (some, False, {f"{some}.json"} | loaders), (None, False, every)):
            with self.subTest(wanted=wanted, crop=crop), mock.patch.object(ft, "_load", side_effect=ft._load) as load:
                ft.Choice(wanted, {}, crop=crop)
                self.assertEqual({call.args[0].name for call in load.call_args_list}, needed)

    def test_a_file_with_another_name_than_a_version_stops_only_the_image_for_all_firmwares(self):
        """Such as a copy that somebody has left in the folder. The name was made into numbers before, also for a build that needs none."""
        for name in ("backup.json", "2.2.0 copy.json"):
            (self.firmware / name).write_text(self.some.read_text(encoding="utf-8"), encoding="utf-8")
            with self.subTest(name=name):
                self.assertNotIn(Path(name).stem, ft.firmwares())
                for wanted, starts in ((ft.HOME, [ft.HOME]), (self.some.stem, [ft.HOME, self.some.stem])):
                    self.assertEqual(ft.Choice(wanted, {}).record()["starts_on"], starts)
                with self.assertRaisesRegex(ValueError, re.escape(name) + ": a file here is named after its firmware"):
                    ft.Choice(ft.ALL, {})
            (self.firmware / name).unlink()

    def test_a_build_with_a_dump_reads_no_file_of_another_firmware(self):
        """It goes on to the compiler, which is missing here."""
        self.damaged(self.some)
        with tempfile.TemporaryDirectory() as tmp, self.assertRaisesRegex(ValueError, "Required toolchain executable missing"):
            build_mod.build_image(rom_path=Path(tmp) / "rom.bin", profile="extras", record_indicator="ding",
                                  toolchain_dir=Path(tmp), output_dir=Path(tmp) / "out")

    def test_every_part_of_a_file_is_under_the_checksum(self):
        data = json.loads(self.some.read_text())
        for key in data:
            with self.subTest(key=key):
                self.some.write_text(json.dumps({k: v for k, v in data.items() if k != key}))
                with self.assertRaisesRegex(ValueError, "does not fit its checksum"):
                    ft.known()

    def test_a_missing_file_of_the_camera_stops_the_tool(self):
        (ft.CAMERA_DIR / f"{ft.CAMERA}.json").unlink()
        self.some.write_text(json.dumps({**json.loads(self.some.read_text(encoding="utf-8")), "about": "an older text"}))
        before = self.some.read_bytes()
        for call in (lambda: ft.main([str(self.some)]), ft.camera_model):
            with self.assertRaisesRegex(ValueError, f"{ft.CAMERA}.json: the file with the number of this camera model is missing"):
                call()
        self.assertEqual(self.some.read_bytes(), before)

    def test_the_number_of_the_camera_model(self):
        path = ft.CAMERA_DIR / f"{ft.CAMERA}.json"
        good = json.loads(path.read_text())
        for change in ({"model": "0x00000000"}, {"model": "0xFFFFFFFF"}, {"model_address": "0xE4000000"}, {"model_address": "0xE3FF9015"}):
            path.write_text(json.dumps({**good, **change}))
            with self.subTest(change=change):
                with self.assertRaisesRegex(ValueError, "does not fit its checksum"):
                    ft.camera_model()
                ft.write_file(path)
                with self.assertRaisesRegex(ValueError, "no number of a model"):
                    ft.camera_model()

    def test_a_cut_file(self):
        text = self.some.read_text()
        for part in (0, 0.1, 0.5, 0.99):
            self.some.write_text(text[: int(len(text) * part)])
            with self.assertRaisesRegex(ValueError, re.escape(self.some.name) + ".*cut off"):
                ft.known()
        self.some.write_text(text.replace('"numbers": {', '"numbers": {"JOB_STATE_MAIN": {"number": "0x0000A000"},'))
        with self.assertRaisesRegex(ValueError, "twice"):
            ft.known()

    def test_the_way_a_file_is_written_does_not_count(self):
        text = self.some.read_text()
        self.some.write_bytes(text.replace("\n", "\r\n").encode())
        self.assertTrue(ft.known())
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(ft.main([str(self.some)]), 0)
        self.assertEqual(self.some.read_bytes(), text.encode())

    def test_wrong_files_are_refused_also_with_a_right_checksum(self):
        def numbers(**changes):
            """The numbers with one that is changed."""
            return lambda d: d["numbers"].update({name: {"number": number} for name, number in changes.items()})

        def region(name, address):
            """The regions with one that is changed."""
            return lambda d: d["code"]["every image"].update({name: {"address": address, "checksum": "0x00000001"}})
        before = self.some.read_text()
        moved = lambda name: f"0x{int(json.loads(before)['numbers'][name]['number'], 16) + 16:08X}"
        for text, change in (
            ("not in canon_names.tsv: NOBODY", numbers(NOBODY="0x00000001")),
            ("no whole word", numbers(JOB_STATE_MAIN="0x0000A001")),
            ("the sum of 2.2.1", numbers(FIRMWARE_SUM=canon_names.NAMES["FIRMWARE_SUM"].home)),
            ("also in the file of boot loader", numbers(CAMIF_CHECK_READY="0xE000D077")),
            ("every firmware needs RESIDENT_BASE", lambda d: d["numbers"].pop("RESIDENT_BASE")),
            ("memory that Canon's firmware leaves free", numbers(RESIDENT_BASE="0x00001000")),
            ("memory that Canon's firmware leaves free", numbers(RESIDENT_BASE=moved("RESIDENT_BASE"))),
            ("memory that Canon's firmware leaves free", numbers(OBJECTS_START=moved("OBJECTS_START"))),
            ("startup_4k: 0xDFFFF000 is not in Canon's ROM", region("startup_4k", "0xDFFFF000")),  # before its first byte
            ("startup_4k: 0xE3FFF004 is not in Canon's ROM", region("startup_4k", "0xE3FFF004")),  # its last word is behind the ROM
            ("shutter_delete_task needs another number of words", region("shutter_delete_task", "0xE047E82B")),
            ("named after", lambda d: d.update(firmware="1.0.0")),
            ("started_on_camera", lambda d: d.update(started_on_camera="no")),
            ("boot loader has no file", lambda d: d.update(boot_loader="7.7")),
            ("no option of the builder: screenshots", lambda d: d.update(not_yet={"screenshots": "x"})),
            ("write the number as 0x", region("startup_4k", "-0x1FF00000")),
            ("write the number as 0x", lambda d: d.update(program_crc32="0x112345678")),
            ("nobodys_region is no region", region("nobodys_region", "0xE0000000"))):
            data = json.loads(before)
            change(data)
            self.some.write_text(json.dumps(data))
            ft.write_file(self.some)
            with self.subTest(text=text), self.assertRaisesRegex(ValueError, text):
                ft.known()


class FromADump(unittest.TestCase):
    """The checksums of a firmware's file, made from a dump: here an invented one, of zeros with Canon's bytes at the hooks."""

    @classmethod
    def setUpClass(cls):
        cls.path = sorted((ft.FIRMWARE_DIR / ft.CAMERA).glob("*.json"), key=lambda p: ft.order(p.stem))[-1]  # the newest
        data = json.loads(cls.path.read_text(encoding="utf-8"))
        cls.rom = bytearray(len(ft.ROM))
        cls.rom[ft.PROGRAM - 4 : ft.PROGRAM] = b"boot"  # with a boot loader
        given = {name: row["number"] for name, row in data["numbers"].items()}
        for hook in no_dump.all_hooks():
            name, before = canon_names.named(int(hook["va"], 16)), hook["original_hex"].lower()
            if name and name.name in given:
                other = next((n.name for n in canon_names.NAMES.values() if n.kind == "bytes" and n.home == before), None)
                at = int(given[name.name], 16) - ft.ROM.start
                cls.rom[at : at + hook["length"]] = bytes.fromhex(given.get(other, before))
        cls.hook = int(given["HOOK_WAVEFORM_OPEN"], 16) - ft.ROM.start
        cls.data = {**data, "program_crc32": f"0x{zlib.crc32(cls.rom[ft.PROGRAM : ft.PROGRAM + ft.SUMMED]):08X}"}

    def make(self, data=None, rom=None):
        return ft.from_rom(self.path, data or self.data, bytes(self.rom if rom is None else rom))

    def test_each_checksum_is_that_of_its_place(self):
        found = self.make()
        self.assertEqual(found["numbers"], self.data["numbers"], "it never writes a number")
        sizes = {r["name"]: key[1] for regions in no_dump.described().values() for key, r in regions.items()}
        rows = [(name, r, sizes[name]) for regions in found["code"].values() for name, r in regions.items()]
        rows += [(address, {**r, "address": address}, 4096) for pages in found["more_code"].values() for address, r in pages.items()]
        self.assertGreater(len(rows), 250)
        for name, row, size in rows:
            at, words = no_dump.whole_words({"address": int(row["address"], 16), "bytes": size})
            at -= ft.ROM.start
            self.assertEqual(int(row["checksum"], 16), no_dump.checksum(bytes(self.rom[at : at + 4 * words])), name)

    def test_a_dump_of_another_firmware_is_refused(self):
        rom = bytearray(self.rom)
        rom[ft.PROGRAM] ^= 1
        with self.assertRaisesRegex(ValueError, "this is no dump of it"):
            self.make(rom=rom)

    def test_other_bytes_at_a_hook_are_refused(self):
        rom = bytearray(self.rom)
        rom[self.hook] ^= 1
        with self.assertRaisesRegex(ValueError, "HOOK_WAVEFORM_OPEN: Canon's bytes there are not those"):
            self.make(rom=rom)

    def test_a_dump_without_a_boot_loader_leaves_its_checksums_as_they_are(self):
        """The files of some updates bring none. An empty place says nothing about the boot loader in the camera."""
        for byte in (0x00, 0xFF):
            rom = bytearray(self.rom)
            rom[: ft.PROGRAM] = bytes([byte]) * ft.PROGRAM
            data = {**self.data, "code": {group: {name: {**r, "checksum": "0x12345678"} for name, r in regions.items()}
                                          for group, regions in self.data["code"].items()}}
            for name, row in ft._regions(self.make(data, rom)).items():
                in_loader = int(row["address"], 16) < ft.ROM.start + ft.PROGRAM
                self.assertEqual(row["checksum"] == "0x12345678", in_loader, name)

    def test_a_region_that_nobody_knows_is_refused_by_its_name(self):
        data = {**self.data, "code": {**self.data["code"], "x": {"nobodys_region": {"address": "0xE0100000", "checksum": "0x00000000"}}}}
        with self.assertRaisesRegex(ValueError, "no region of region_checksums.json: nobodys_region"):
            self.make(data)

    def test_the_tool_takes_one_file_with_a_dump(self):
        with contextlib.redirect_stderr(io.StringIO()) as said, self.assertRaises(SystemExit):
            ft.main(["--rom", "dump.bin"])
        self.assertIn("--rom needs one FILE", said.getvalue())


class VideoTools(unittest.TestCase):
    """The options that show or set something over the live picture, on the firmwares of the repository."""
    OPTIONS = ("marker_lines", "marker_frame", "false_color", "false_color_key", "scopes", "video_menu", "quick_row",
               "histogram", "cie_diagram", "playback_scopes")
    GROUPS = ("markers", "false color", "false color key", "scopes", "video menu", "quick row", "CIE diagram", "diagrams in 8K MP4 and 4K 100p/120p")
    WITH_THEM = [f for f in ft.known() if ft.order(f.firmware) >= (1, 8, 1)]

    def test_1_8_1_and_newer_have_all_of_them(self):
        self.assertEqual({f.firmware for f in self.WITH_THEM}, {"2.2.0", "2.1.0", "2.0.0", "1.9.0", "1.8.1"})
        for f in ft.known():
            with self.subTest(firmware=f.title):
                wanted = {} if f in self.WITH_THEM else dict.fromkeys(self.OPTIONS, "the video tools need firmware 1.8.1 or newer")
                self.assertEqual({o: why for o, why in f.not_yet.items() if o in self.OPTIONS}, wanted)

    def test_every_checksum_of_theirs_is_made(self):
        """0x00000000 stands in a file until the checksum is made from a dump."""
        for f in self.WITH_THEM:
            made = [f.code[key][1] for group in self.GROUPS for key in no_dump.described()[group] if key in f.code]
            made += [checksum for group in self.GROUPS for checksum in f.more_code.get(group, {}).values()]
            self.assertGreater(len(made), 100, f.title)
            self.assertNotIn(0, made, f.title)

    def test_the_place_of_the_movie_size_is_that_of_each_firmware(self):
        """A place inside an object is too small a number for the build to notice that it has no name. On 1.8.1 it is another one."""
        self.assertEqual({f.firmware: f.numbers["SETTING_MOVIE_SIZE"] for f in self.WITH_THEM},
                         {**dict.fromkeys(("2.2.0", "2.1.0", "2.0.0", "1.9.0"), "0x00000F60"), "1.8.1": "0x00000F5C"})

    def test_the_place_of_the_zebra_is_that_of_each_firmware(self):
        """The levels of Canon's zebra, which stand as lines on the waveform. Four bytes earlier on 1.8.1."""
        self.assertEqual({f.firmware: f.numbers["SETTING_ZEBRA"] for f in self.WITH_THEM},
                         {f.firmware: "0x00002168" if f.firmware == "1.8.1" else "0x0000216C" for f in self.WITH_THEM})

    def test_every_number_that_their_code_uses_is_there(self):
        folder = SRC.parent / "experimental" / "video_tools"
        text = "".join(p.read_text(encoding="utf-8") for part in ("src", "inc") for p in (folder / part).glob("*.[chS]"))
        used = {n.name for n in canon_names.NAMES.values() if n.kind != "fixed" and re.search(rf"\bCANON_{n.name}\b", text)}
        used -= {part.switch for part in ft.PARTS.values()}  # the builder puts these in, no file
        self.assertGreater(len(used), 100)
        for f in self.WITH_THEM:
            with self.subTest(firmware=f.title):
                self.assertFalse(sorted(used - set(f.numbers)))
                self.assertIsNone(ft.check_sizes(ft.numbers(f.numbers, f.code), ft.home_numbers(), ["canon_dialog_count"]))

    def test_every_function_of_canon_is_compared_in_each_choice_of_options(self):
        """On 2.2.1 and on each other firmware, by the regions of just these options. The key and the menu share the code for Canon's dialogs."""
        menu = (*scopes.CALLS, *scopes.PAGE_CALLS, *video_menu.MENU_CALLS, *filter(None, video_menu.FILE_CALLS), *false_color_key.CALLS, *video_page.CALLS,
                *(canon_names.NAMES[n].number for n in (*video_page.FRAME_CALLS, *video_page.NUMBER_CALLS)))
        choices = {("markers",): (markers.CLEAR,), ("false_color",): false_color.CALLS, ("false_color", "false_color_key"): (*false_color.CALLS, *false_color_key.CALLS),
                   ("scopes",): (*scopes.CALLS, *video_menu.MENU_CALLS, *filter(None, video_menu.FILE_CALLS)), ("scopes", "video_menu"): menu,
                   ("scopes", "video_menu", "quick_row"): (*menu, canon_names.NAMES["GUI_POST_EVENT"].number)}
        for extras, calls in choices.items():
            regions = no_dump.regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, extras)
            names = {canon_names.named(call).name for call in calls}
            for f in (None, *self.WITH_THEM):
                if f:
                    choice = ft.Choice(f.firmware, {}, [f])
                    choice.compares(regions, no_dump.groups(extras))
                    places = [(f.code[no_dump.key(r)][0], r["bytes"]) for r in regions if no_dump.key(r) in f.code]
                    places += [(address, ft.PAGE) for address, _ in choice.more_code[f.title]]
                else:
                    places = [no_dump.key(r) for r in regions]
                number = lambda name: int(f.numbers[name], 16) if f else canon_names.NAMES[name].number
                with self.subTest(firmware=f.title if f else ft.HOME, options=extras):
                    self.assertEqual([n for n in sorted(names) if not any(a <= number(n) & ~1 < a + size for a, size in places)], [])


class MorePages(unittest.TestCase):
    """What stands in one page of 2.2.1 can lie in two pages of another firmware: then the image compares one more."""
    REGIONS = [{"name": "a", "address": 0xE0100000, "bytes": 4096}, {"name": "b", "address": 0xE0200000, "bytes": 4096}]
    CODE = {(0xE0100000, 4096): (0xE0100000, 5), (0xE0200000, 4096): (0xE0300000, 6)}

    def choice(self):
        more = {"scopes": {0xE0400000: 7, 0xE0300000: 6}, "markers": {0xE0500000: 8}}
        return ft.Choice(None, {}, [invented(firmware="1.1.0", code=self.CODE, more_code=more), invented(firmware="1.0.0", code=self.CODE)])

    def test_only_those_of_the_options_and_none_twice(self):
        choice = self.choice()
        choice.compares(self.REGIONS, ["every image", "scopes"])
        self.assertEqual(choice.more_pages, 1, "0xE0300000 is compared as region b")
        self.assertEqual(choice.more_numbers(self.CODE, "1.1.0 with boot loader 0.99"), {"canon_code_more_0": 0xE0400000, "canon_sum_more_0": 7})
        self.assertEqual(choice.more_numbers(self.CODE, "1.0.0 with boot loader 0.99"), {"canon_code_more_0": 0xE0100000, "canon_sum_more_0": 5},
                         "nothing more there, so a page is compared again")
        choice.compares(self.REGIONS, ["every image"])
        self.assertEqual((choice.more_pages, choice.more_numbers(self.CODE)), (0, {}))
        choice.compares(self.REGIONS, ["scopes", "markers"])
        self.assertEqual(choice.more_pages, 2)

    def test_2_2_1_compares_a_page_again(self):
        choice = self.choice()
        regions = no_dump.regions()
        choice.compares(regions, ["scopes"])
        page = next(no_dump.key(r) for r in regions if r["bytes"] == 4096)
        home = choice.home_numbers()
        self.assertEqual((home["canon_code_more_0"], home["canon_sum_more_0"]), (page[0], no_dump.load_checksums()[page]))

    def test_the_list_in_the_image_has_a_row_for_each(self):
        sums = no_dump.load_checksums()
        rows = lambda more: no_dump.facts(no_dump.regions(), sums, no_dump.stand_in(), linked=True, more=more).splitlines()
        self.assertEqual(len(rows(2)), len(rows(0)) + 2)
        self.assertEqual(sum("canon_code_more_" in line and "canon_sum_more_" in line for line in rows(2)), 2)


class WhatIsMissing(unittest.TestCase):
    """The refusal says in words what a firmware's file lacks."""

    def test_names_and_regions(self):
        name, key = canon_names.NAMES["GUI_SETTINGS"], next(iter(no_dump.described()["scopes"]))
        text = ft.in_words([name.symbol, ft.code_symbol(*key), ft.code_symbol(*key, "sum")])
        region = no_dump.described()["scopes"][key]
        self.assertEqual(text, f"no number for GUI_SETTINGS ({name.what}); Canon's code {region['name']} was not compared there ({region['purpose']})")
        self.assertTrue(ft.in_words([n.symbol for n in list(canon_names.NAMES.values())[-60:] if n.kind != "bytes"][:5]).endswith("; and 2 more"))

    def test_a_table_that_is_too_long_for_its_memory(self):
        home = {"canon_dialog_count": 621}
        self.assertIsNone(ft.check_sizes({"canon_dialog_count": 608}, home, ["canon_dialog_count"]))
        self.assertIsNone(ft.check_sizes({"canon_dialog_count": 700}, home, []), "an image without that table")
        self.assertIn("DIALOG_COUNT is 700 there, and R Mod has memory for 621",
                      ft.check_sizes({"canon_dialog_count": 700}, home, ["canon_dialog_count"]))

    def test_a_dialog_that_canon_does_not_have(self):
        home, used = {"canon_dialog_count": 621}, ["canon_dialog_count", "canon_dialog_line_page"]
        for number, fits in ((1, True), (608, True), (0, False), (609, False)):
            why = ft.check_sizes({"canon_dialog_count": 608, "canon_dialog_line_page": number}, home, used)
            self.assertEqual(why, None if fits else f"DIALOG_LINE_PAGE is {number} there, and Canon has no dialog with this number")
        self.assertIsNone(ft.check_sizes({"canon_dialog_count": 608, "canon_dialog_line_page": 609}, home, used[:1]), "an image without it")


class CalledNames(unittest.TestCase):
    """What R Mod calls has to be compared first, on each firmware: every function of Canon's in the sources lies in a region of an
    image with the option that calls it. A page of 2.2.1 is no proof for an older version, where a function can lie outside it."""
    XPAN = SRC.parent / "experimental" / "xpan"
    ONLY_COMPARED = {  # addresses that R Mod compares with a value and never calls
        "LOG_COPY_CALLER": "return address, tells who writes to the log",
        "REC_CONFIRMED_CALLER": "return address, tells why the state of the recording changes",
        "UIOPE_POST_KEY": "one_press.c compares it with a word in Canon's memory",
        "COUNTER_INTERRUPT": "waveform_open_driver.c compares it with Canon's table of interrupts",
        "WAVEFORM_INTERRUPT": "waveform_open_driver.c compares it with Canon's table of interrupts",
    }
    DEFINE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)((?:[^\n]*\\\n)*[^\n]*)", re.M)

    @staticmethod
    def text(path):
        """A source without its comments."""
        return re.sub(r"/\*.*?\*/|//[^\n]*", " ", path.read_text(encoding="utf-8"), flags=re.S)

    def names_in(self, paths):
        """The functions and places of Canon that these sources name, also through the macros of any header."""
        folders = (SRC, self.XPAN, self.XPAN / "resident", xpan_build.VIDEO_SRC_DIR, xpan_build.VIDEO_INC_DIR)
        headers = [p for folder in folders for p in folder.glob("*.h") if p != canon_names.HEADER]
        macros = {}
        for path in (*headers, *paths):
            for name, body in self.DEFINE.findall(self.text(path)):
                macros.setdefault(name, set()).update(re.findall(r"\w+", body))
        words, seen = {w for p in paths for w in re.findall(r"\w+", self.DEFINE.sub("", self.text(p)))}, set()
        while words:
            word = words.pop()
            seen.add(word)
            words |= macros.get(word, set()) - seen
        return {n for n, name in canon_names.NAMES.items() if name.kind in ("code", "place") and "CANON_" + n in seen}

    def modules(self, c_modules, asm_modules):
        """Their files."""
        return [xpan_build._option_source(name) for name in (*(f"{name}.c" for name in c_modules), *(name for name, _ in asm_modules))]

    def outside(self, names, regions, firmwares, groups=()):
        """Those of the names that lie in no region, nor in one of the pages that a version compares more for these groups: name and version."""
        inside = lambda number, places: any(start <= number & ~1 < start + size for start, size in places)
        out = {(n, ft.HOME) for n in names if not inside(canon_names.NAMES[n].number, map(no_dump.key, regions))}
        for f in firmwares:
            places = [(f.code[no_dump.key(e)][0], e["bytes"]) for e in regions]
            places += [(page, ft.PAGE) for group in groups for page in f.more_code.get(group, ())]
            out |= {(n, f.title) for n in names if n in f.numbers and not inside(int(f.numbers[n], 16), places)}
        return out

    def test_each_called_function_lies_in_a_compared_region_on_every_firmware(self):
        every = [p for folder in (SRC, self.XPAN / "resident") for p in folder.glob("*.[cS]")]
        runtime = every + self.modules(sum(xpan_build._modules(False)[:2], ()), xpan_build._modules(False)[2])
        crop = every + self.modules(sum(xpan_build._modules(True)[:2], ()), xpan_build._modules(True)[2])
        optional = {m.__name__: self.modules(m.C_MODULES, m.ASM_MODULES) for m in (record_indicator, screenshot, shutter_count, crop_ratio)}
        # Each video tool: one of its options, its files, and the lists of regions that an image with it compares.
        page = scopes.c_modules(True)
        video = (("marker_lines", self.modules(markers.C_MODULES, markers.ASM_MODULES), ("markers",)),
                 ("false_color", self.modules(false_color.C_MODULES, ()), ("false_color",)),
                 ("false_color_key", self.modules(false_color_key.C_MODULES, ()), ("false_color", "false_color_key")),
                 ("scopes", self.modules(scopes.C_MODULES, scopes.ASM_MODULES), ("scopes",)),
                 ("video_menu", self.modules(page, scopes.ASM_MODULES), ("scopes", "video_menu")),
                 ("quick_row", self.modules((*page, *quick_row.C_MODULES), (*scopes.ASM_MODULES, ("quick_touch_hook.S", None))),
                  ("scopes", "video_menu", "quick_row")),
                 ("scopes_fast_modes", self.modules((*page, *single_pass.C_MODULES), scopes.ASM_MODULES), ("scopes", "video_menu", "scopes_fast_modes")),
                 *((o, self.modules((*page, *counted.c_modules((o,))), scopes.ASM_MODULES),
                    ("scopes", "video_menu", *(("cie_diagram",) if counted.uses_copy_unit((o,)) else ()))) for o in counted.FLAGS))
        found, contracts, seen, missing = ft.known(), (no_dump.TARGET_CONTRACT, no_dump.XPAN_TARGET_CONTRACT), set(), set()
        for paths, regions, firmwares, groups in (
                (runtime, no_dump.regions(*contracts), found, ()),
                *((optional[o], no_dump.regions(*contracts, (o,)), found, ()) for o in optional if o != "crop_ratio"),
                *((paths, no_dump.regions(*contracts, compared), [f for f in found if o not in f.not_yet], no_dump.groups(compared)) for o, paths, compared in video),
                (crop + optional["crop_ratio"], no_dump.regions(*contracts, ("crop_ratio",), crop=True), (), ())):  # the crop: 2.2.1 only
            names = self.names_in(paths)
            self.assertTrue(names)
            seen |= names
            missing |= self.outside(names, regions, firmwares, groups)
        # What no source names comes from config/firmware.json, and every image uses it.
        rest = {n for n, name in canon_names.NAMES.items() if name.kind in ("code", "place")} - seen
        missing |= self.outside(rest, no_dump.regions(), found)
        self.assertEqual({(n, v) for n, v in missing if n not in self.ONLY_COMPARED}, set())
        self.assertEqual({n for n, _ in missing}, set(self.ONLY_COMPARED), "a name in the list is compared now: take it out")


class Choices(unittest.TestCase):
    """Which firmwares come into an image."""
    AVAILABLE = [invented(firmware="1.1.0", started_on_camera=True), invented(firmware="1.0.0", boot_loader="0.2"),
                 invented(firmware="1.0.0", boot_loader="0.1"), invented(firmware="0.9.0", not_yet={"screenshot": "other"})]

    def choice(self, wanted=None, **options):
        """A choice among three invented firmwares."""
        return ft.Choice(wanted, options, self.AVAILABLE)

    def test_all_firmwares_on_which_the_options_work(self):
        self.assertEqual(self.choice().record(), {
            "wanted": "all",
            "starts_on": ["2.2.1", "1.1.0", "1.0.0", "0.9.0"], "has_run_on_a_camera": ["2.2.1", "1.1.0"], "left_out": {},
            "keeps_boot_loader": [], "known_boot_loaders": []})
        choice = self.choice("all", screenshot="rate")
        self.assertEqual((choice.record()["starts_on"], choice.left_out),
                         (["2.2.1", "1.1.0", "1.0.0"], {"0.9.0": "screenshot: other"}))
        self.assertEqual(self.choice(screenshot="off").left_out, {})
        text = ft.message(choice.record())
        for part in ("starts on firmware 2.2.1, 1.1.0, 1.0.0. On any other R Mod does not start",
                     "Only 2.2.1, 1.1.0 has ever run on a camera", "Nobody has tried 1.0.0 yet", "Left out: 0.9.0 (screenshot: other)"):
            self.assertIn(part, text)

    def test_a_camera_that_keeps_its_boot_loader_may_have_an_unknown_one(self):
        """The build says so for the firmwares in the image whose update brings none, and only for them."""
        available = [invented(firmware="1.1.0", boot_loader="0.2")] + [
            invented(firmware=firmware, boot_loader=loader, keeps_loader=True, not_yet=not_yet)
            for firmware, not_yet in (("1.0.0", {}), ("0.9.0", {"screenshot": "other"})) for loader in ("0.2", "0.1")]
        for wanted, options, keeps in ((None, {}, ["1.0.0", "0.9.0"]), (None, {"screenshot": "rate"}, ["1.0.0"]), ("1.0.0", {}, ["1.0.0"])):
            record = ft.Choice(wanted, options, available).record()
            with self.subTest(wanted=wanted, options=options):
                self.assertEqual((record["keeps_boot_loader"], record["known_boot_loaders"]), (keeps, ["0.2", "0.1"]))
                self.assertIn(f"update to {', '.join(keeps)} brings no boot loader", ft.message(record))
                self.assertIn("R Mod knows 0.2, 0.1. Which one a camera has from the factory is not known", ft.message(record))
        for wanted in ("1.1.0", ft.HOME):
            self.assertNotIn("brings no boot loader", ft.message(ft.Choice(wanted, {}, available).record()))
        old = {k: v for k, v in ft.ONLY_HOME.items() if "boot_loader" not in k}  # the record of an older build
        self.assertEqual(ft.message(old), ft.message(ft.ONLY_HOME))

    def test_one_firmware(self):
        self.assertFalse(self.choice("2.2.1"))
        self.assertNotIn("Nobody", ft.message(self.choice("2.2.1").record()))
        self.assertEqual([f.boot_loader for f in self.choice("1.0.0").chosen], ["0.2", "0.1"])
        with self.assertRaisesRegex(ValueError, "do not work on firmware 0.9.0 yet: screenshot: other"):
            self.choice("0.9.0", screenshot="rate")
        with self.assertRaisesRegex(ValueError, "no numbers for 5.5.5; there are numbers for 2.2.1, 1.1.0, 1.0.0, 0.9.0"):
            self.choice("5.5.5")


class Builder(unittest.TestCase):
    """The options of the builder."""

    def test_xpan_without_a_dump_only_on_firmware_with_the_crop_regions(self):
        for wanted in (None, ft.ALL, ft.HOME):
            choice = ft.Choice(wanted, {}, crop=True)
            self.assertFalse(choice)
            self.assertEqual(choice.record()["starts_on"], [ft.HOME])
            self.assertEqual(set(choice.left_out), set() if wanted == ft.HOME else set(ft.firmwares()) - {ft.HOME})
        for firmware in ft.firmwares():
            if firmware != ft.HOME:
                with self.assertRaisesRegex(ValueError, "framing table, menu symbol and crop pages.*2.2.1.*without the crop"):
                    build_mod.build_image(rom_path=None, profile="xpan-crop", firmware=firmware,
                                          toolchain_dir=Path("t"), output_dir=Path("o"))

    def test_with_a_dump_only_the_firmware_of_the_dump(self):
        other = ft.firmwares()[-1]
        for firmware in ("all", other):
            with self.assertRaisesRegex(ValueError, "with --rom starts on firmware 2.2.1 only"):
                build_mod.build_image(rom_path=Path("rom.bin"), startup_wav=Path("a"), shutter_wav=Path("b"),
                                      toolchain_dir=Path("t"), output_dir=Path("o"), firmware=firmware)
        with contextlib.redirect_stderr(io.StringIO()) as error, self.assertRaises(SystemExit):
            build_mod.main(["--rom", "r", "--startup-wav", "a", "--shutter-wav", "b", "--toolchain", "t", "--output", "o",
                            ft.FLAG, other])
        self.assertIn("with --rom starts on firmware 2.2.1 only", error.getvalue())

    def test_an_unknown_firmware_stops_before_anything_is_written(self):
        with tempfile.TemporaryDirectory() as tmp, self.assertRaisesRegex(ValueError, "no numbers for 9.9.9"):
            out = Path(tmp) / "out"
            build_mod.build_image(rom_path=None, startup_wav=Path("a"), shutter_wav=Path("b"), toolchain_dir=Path("t"),
                                  output_dir=out, firmware="9.9.9")
        self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
