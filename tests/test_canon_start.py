"""Host tests of src/r5_221/canon_start.c: the way back to Canon on another firmware. The boot loader here is made up:
random bytes with a hand-over that this file assembles itself."""
import ctypes
import json
from pathlib import Path
import random
import re
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src" / "r5_221"
XPAN = ROOT / "src" / "experimental" / "xpan"
sys.path.insert(0, str(XPAN / "tools"))

from host_cc import find_host_cc

FIRMWARE = json.loads((ROOT / "config" / "firmware.json").read_text())
MAIN, SLOT = FIRMWARE["main_start"], FIRMWARE["secondary_slot"]
BYTES = MAIN - FIRMWARE["rom_base"]
PLACE = 0xB9B0  # on R5 2.2.1
BASE, FILE = FIRMWARE["rom_base"], FIRMWARE["autoexec_base"]
PREPARE = FIRMWARE["camif_fixup"] - 1 - BASE
STATUS = FIRMWARE["camif_status"] - 1 - BASE
CALLED = 0xCF74  # on R5 2.2.1, 4 bytes before the function that is called
DMB_SY = (0xF3BF, 0x8F5F)


def add_w(rd, rn, number):
    """add.w rd, rn, #number"""
    return (0b1111_0001_0000_0000 | rn, rd << 8 | number)


def ldr_literal(rt, distance):
    """ldr rt, [pc, #distance]"""
    return (0b01001 << 11 | rt << 8 | distance // 4,)


def str_word(rt, rn, distance=0):
    """str rt, [rn, #distance]"""
    return (0b01100 << 11 | distance // 4 << 6 | rn << 3 | rt,)


def bx(rm):
    """bx rm"""
    return (0b010001110 << 7 | rm << 3,)


def hand_over(address=0, pointer=1, distance=8):
    """Set the Thumb bit, store the address through a literal, barrier, jump."""
    units = (*add_w(address, address, 1), *ldr_literal(pointer, distance), *str_word(address, pointer), *DMB_SY,
             *bx(address))
    return struct.pack("<7H", *units)


HAND_OVER = hand_over()


def loader(*places, slot=SLOT, main=MAIN, code=HAND_OVER, distance=8):
    """An invented boot loader: random bytes, a hand-over at each of the places, and the address of Canon's program."""
    data = bytearray(random.Random(1).randbytes(BYTES))
    if main is not None:
        struct.pack_into("<I", data, 0x6C14, main)  # any place: the loader has to name Canon's firmware somewhere
    for at in places:
        data[at : at + len(code)] = code
        struct.pack_into("<I", data, ((at + 8) & ~3) + distance, slot)  # pc = the load at + 4, and 4 ahead of it
    return data


class Part(ctypes.Structure):
    """struct canon_start_part"""
    _fields_ = [("sum", ctypes.c_uint), ("crc", ctypes.c_uint), ("start", ctypes.c_ubyte * 3), ("end", ctypes.c_ubyte * 3),
                ("rest", ctypes.c_ubyte)]


class Known(ctypes.Structure):
    """struct canon_start_known"""
    _fields_ = [("prepare", Part), ("called", Part * 2), ("status", Part), ("own_word", ctypes.c_uint)]


class Camera(ctypes.Structure):
    """struct canon_start_camera"""
    _fields_ = [("loader", ctypes.c_void_p)] + [(n, ctypes.c_uint) for n in ("bytes", "base", "main_start", "known_slot", "file")]


def pieces(part):
    """First and last byte of each piece of the function that is compared."""
    return list(zip(part.start, part.end))


def made_up(like, seed=2):
    """A made-up function with the same pieces as a part of canon_start.c, and the part that names it."""
    code = random.Random(seed).randbytes(like.end[2])
    crc = zlib.crc32(b"".join(code[a:b] for a, b in pieces(like)))
    return code, Part(sum(struct.unpack_from(f"<{like.end[0] // 2}H", code)), crc, like.start, like.end, like.rest)


def call(at, target):
    """bl from at to target"""
    way = (target - at - 4) & 0x1FFFFFF
    sign, bit23, bit22 = way >> 24, way >> 23 & 1, way >> 22 & 1
    return struct.pack("<2H", 0b11110 << 11 | sign << 10 | way >> 12 & 0x3FF,
                       0b1101 << 12 | (bit23 ^ sign ^ 1) << 13 | (bit22 ^ sign ^ 1) << 11 | way >> 1 & 0x7FF)


class CanonStartTests(unittest.TestCase):
    """The search, the comparison and the decision, compiled for the PC."""

    @classmethod
    def setUpClass(cls):
        """Compiles canon_start.c. Known functions are invented ones with the same pieces, so no code of Canon is needed."""
        cls.tmp = tempfile.TemporaryDirectory()
        lib = Path(cls.tmp.name) / "canon_start.so"
        proc = subprocess.run(
            [find_host_cc(), "-std=c11", "-shared", "-fPIC", "-Wall", "-Wextra", "-Werror", "-I", str(SRC),
             str(SRC / "canon_start.c"), "-o", str(lib)],
            capture_output=True, text=True,
        )
        if proc.returncode != 0:
            raise AssertionError(proc.stdout + proc.stderr)
        cls.lib = ctypes.CDLL(str(lib))
        cls.lib.canon_start_slot.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint]
        cls.lib.canon_start_slot.restype = ctypes.c_uint
        cls.lib.canon_start_find.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.POINTER(Part)]
        cls.lib.canon_start_find.restype = ctypes.c_uint
        cls.PREPARED, cls.STATUS = ctypes.CFUNCTYPE(None), ctypes.CFUNCTYPE(ctypes.c_uint)
        cls.lib.canon_start_load_camif.argtypes = [cls.PREPARED, cls.STATUS, ctypes.c_uint]
        cls.lib.canon_start_load_camif.restype = ctypes.c_uint
        cls.lib.canon_start_find_prepare.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.POINTER(Known)]
        cls.lib.canon_start_find_prepare.restype = ctypes.c_uint
        cls.WORD = ctypes.CFUNCTYPE(ctypes.c_uint, ctypes.c_uint)
        cls.LOAD = ctypes.CFUNCTYPE(ctypes.c_uint, ctypes.c_uint, ctypes.c_uint)
        cls.lib.canon_start_decide.argtypes = [ctypes.POINTER(Camera), ctypes.POINTER(Known), cls.WORD, cls.LOAD]
        cls.lib.canon_start_decide.restype = ctypes.c_uint
        cls.real = Known.in_dll(cls.lib, "canon_start_known")
        cls.parts = [cls.real.prepare, cls.real.status]
        cls.codes, (prepare, called, status) = zip(*(made_up(part, seed) for seed, part in enumerate(
            (cls.real.prepare, cls.real.called[0], cls.real.status), 2)))
        cls.other_called, other = made_up(cls.real.called[1], 5)  # of the other camera
        cls.known = Known(prepare, (Part * 2)(called, other), status, cls.real.own_word)

    @classmethod
    def tearDownClass(cls):
        """Removes the compiled library."""
        cls.tmp.cleanup()

    def find(self, data, size=None):
        """canon_start_slot on this loader."""
        words = (ctypes.c_uint32 * (len(data) // 4)).from_buffer_copy(data)
        return self.lib.canon_start_slot(words, len(data) if size is None else size, MAIN, SLOT)

    def test_found_on_2_2_1_and_at_any_other_even_place(self):
        for at in (PLACE, 0, 2, PLACE - 4, PLACE - 2, PLACE + 0x1236, BYTES - 22, BYTES - 20):
            with self.subTest(at=hex(at)):
                self.assertEqual(self.find(loader(at)), SLOT)

    def test_the_slot_comes_from_the_loader(self):
        self.assertEqual(self.find(loader(PLACE, slot=SLOT + 0x24)), SLOT + 0x24)

    def test_other_registers_and_another_distance_are_the_same_hand_over(self):
        for address, pointer, distance in ((0, 1, 8), (3, 7, 8), (7, 0, 12), (1, 2, 1020)):
            for at in (PLACE, PLACE + 2):
                with self.subTest(address=address, pointer=pointer, distance=distance, at=hex(at)):
                    data = loader(at, code=hand_over(address, pointer, distance), distance=distance)
                    self.assertEqual(self.find(data), SLOT)

    def test_code_that_does_something_else_is_no_hand_over(self):
        good = [add_w(0, 0, 1), ldr_literal(1, 8), str_word(0, 1), DMB_SY, bx(0)]
        others = ((0, add_w(0, 2, 1)), (0, add_w(2, 0, 1)), (0, add_w(0, 0, 2)), (1, ldr_literal(2, 8)),
                  (1, ldr_literal(0, 8)), (2, str_word(0, 2)), (2, str_word(2, 1)), (2, str_word(0, 1, 4)),
                  (3, (0xF3BF, 0x8F4F)), (4, bx(1)), (4, bx(8)))
        for changed, instruction in ((0, good[0]), *others):
            with self.subTest(changed=changed, instruction=[hex(u) for u in instruction]):
                units = [u for i, part in enumerate(good) for u in (instruction if i == changed else part)]
                data = loader(PLACE, code=struct.pack("<7H", *units))
                self.assertEqual(self.find(data), SLOT if instruction == good[changed] else 0)
        self.assertEqual(self.find(loader(PLACE, code=hand_over(8 | 1, 1))), 0)

    def test_missing_twice_or_cut_off_is_no_answer(self):
        self.assertEqual(self.find(loader()), 0)
        self.assertEqual(self.find(loader(PLACE, PLACE + 0x402)), 0)
        data = loader(PLACE)
        self.assertEqual(self.find(data, PLACE + 20), SLOT)
        for size in (0, 4, PLACE, PLACE + 12, PLACE + 16):
            with self.subTest(size=size):
                self.assertEqual(self.find(data, size), 0)

    def test_every_bit_of_the_instructions_counts(self):
        data = loader(PLACE)
        for bit in range(8 * len(HAND_OVER)):
            data[PLACE + bit // 8] ^= 1 << bit % 8
            self.assertNotEqual(self.find(data), SLOT, bit)  # a bit of the distance leads to another word
            data[PLACE + bit // 8] ^= 1 << bit % 8
        self.assertEqual(self.find(data), SLOT)

    def test_a_loader_that_starts_something_else_is_no_answer(self):
        self.assertEqual(self.find(loader(PLACE, main=None)), 0)
        for slot in (0, SLOT + 1, SLOT + 2, SLOT ^ 0x40000, SLOT & 0xFFFF, MAIN):
            with self.subTest(slot=hex(slot)):
                self.assertEqual(self.find(loader(PLACE, slot=slot)), 0)

    def place(self, data, part, size=None):
        """canon_start_find on this loader."""
        words = (ctypes.c_uint32 * (len(data) // 4)).from_buffer_copy(data)
        return self.lib.canon_start_find(words, len(data) if size is None else size, ctypes.byref(part))

    def test_a_loader_function_is_found_once_and_only_at_its_place_modulo_4(self):
        self.assertEqual([part.rest for part in self.parts], [PREPARE % 4, STATUS % 4])
        for like in self.parts:
            code, part = made_up(like)
            for at in (4, 6, PREPARE, PREPARE + 2, (BYTES - len(code) - 3 & ~3) + like.rest):
                with self.subTest(size=len(code), at=hex(at)):
                    data = loader(PLACE)
                    self.assertEqual(self.place(data, part), 0)
                    data[at : at + len(code)] = code
                    self.assertEqual(self.place(data, part), at if at % 4 == like.rest else 0)
                    self.assertEqual(self.place(data, part, at + len(code) - 2), 0)
            again = 0x80000 + like.rest  # a second time, far from all the places above
            data[again : again + len(code)] = code
            self.assertEqual(self.place(data, part), 0)

    def test_every_bit_of_a_loader_function_counts_but_not_the_gaps(self):
        for like in self.parts:
            code, part = made_up(like)
            at = 4 + like.rest
            data = bytearray(at + len(code) + -(at + len(code)) % 4)
            data[at : at + len(code)] = code
            for bit in range(8 * len(code)):
                data[at + bit // 8] ^= 1 << bit % 8
                counts = any(a <= bit // 8 < b for a, b in pieces(part))
                self.assertEqual(self.place(data, part), 0 if counts else at, bit)
                data[at + bit // 8] ^= 1 << bit % 8

    def camif_loader(self, prepare=PREPARE, called=CALLED, status=STATUS):
        """A loader with a hand-over and the three made-up functions, with the call from the first to the second."""
        data = loader(PLACE)
        for at, code in zip((prepare, called, status), self.codes):
            data[at : at + len(code)] = code
        struct.pack_into("<I", data, called + self.known.own_word, BASE + called + 1)
        self.set_call(data, called + 4, prepare)
        return data

    def set_call(self, data, target, prepare=PREPARE):
        """Lets the call in CamIF_Prepare lead to target."""
        at = prepare + self.known.prepare.end[0]
        data[at : at + 4] = call(at, target)

    def prepare_place(self, data, size=None):
        """canon_start_find_prepare on this loader."""
        words = (ctypes.c_uint32 * (len(data) // 4)).from_buffer_copy(data)
        return self.lib.canon_start_find_prepare(words, len(data) if size is None else size, BASE, ctypes.byref(self.known))

    def test_the_call_leads_to_the_known_function_before_or_behind_it(self):
        for prepare, called in ((PREPARE, CALLED), (PREPARE, 4), (PREPARE, 0x90000), (0xF0000, 0x100),
                                (PREPARE, BYTES - self.known.own_word - 4)):
            with self.subTest(prepare=hex(prepare), called=hex(called)):
                self.assertEqual(self.prepare_place(self.camif_loader(prepare, called)), prepare)
        for prepare, called in ((PREPARE + 2, CALLED), (PREPARE, CALLED + 2)):
            with self.subTest(prepare=hex(prepare), called=hex(called)):
                self.assertEqual(self.prepare_place(self.camif_loader(prepare, called)), 0)

    def test_a_call_to_anything_else_is_not_the_known_function(self):
        data = self.camif_loader()
        for target in (0, 2, -4, -0x1000, CALLED, CALLED + 2, CALLED + 8, BYTES - 4, BYTES, BYTES + 4, 0xFF0000, -0xFF0000):
            with self.subTest(target=hex(target)):
                self.set_call(data, target)
                self.assertEqual(self.prepare_place(data), 0)
        self.set_call(data, CALLED + 4)
        end = CALLED + self.known.own_word + 4
        self.assertEqual(self.prepare_place(data, end), PREPARE)
        self.assertEqual(self.prepare_place(data, end - 2), 0)

    def test_every_bit_of_the_call_and_of_the_called_function_counts(self):
        end = CALLED + self.known.own_word + 4
        data = self.camif_loader()[:end]
        at = PREPARE + self.known.prepare.end[0]
        for first, size in ((at, 4), (CALLED, len(self.codes[1])), (end - 4, 4)):
            for bit in range(8 * size):
                data[first + bit // 8] ^= 1 << bit % 8
                self.assertEqual(self.prepare_place(data), 0, (hex(first), bit))
                data[first + bit // 8] ^= 1 << bit % 8
        self.assertEqual(self.prepare_place(data), PREPARE)

    def test_the_function_of_the_other_camera_is_known_too_and_no_third_one(self):
        self.assertNotEqual(self.real.called[0].crc, self.real.called[1].crc)
        third, _ = made_up(self.real.called[0], 6)
        for code, place in ((self.codes[1], PREPARE), (self.other_called, PREPARE), (third, 0)):
            data = self.camif_loader()
            data[CALLED : CALLED + len(code)] = code
            self.assertEqual(self.prepare_place(data), place)
            self.assertEqual(self.decide(data)[0], SLOT if place else 0)

    def test_every_bit_of_the_function_of_the_other_camera_counts(self):
        data = self.camif_loader()[: CALLED + self.known.own_word + 4]
        data[CALLED : CALLED + len(self.other_called)] = self.other_called
        for bit in range(8 * len(self.other_called)):
            data[CALLED + bit // 8] ^= 1 << bit % 8
            self.assertEqual(self.prepare_place(data), 0, bit)
            data[CALLED + bit // 8] ^= 1 << bit % 8
        self.assertEqual(self.prepare_place(data), PREPARE)

    def decide(self, data, in_slot=FILE + 1, loaded=1):
        """What canon_start_decide answers, and with which addresses it had the programs loaded."""
        words = (ctypes.c_uint32 * (len(data) // 4)).from_buffer_copy(data)
        camera = Camera(ctypes.addressof(words), len(data), BASE, MAIN, SLOT, FILE)
        loads, read = [], []

        def load(prepare, status):
            """In place of the loader's two functions."""
            loads.append((prepare, status))
            return loaded

        def word(address):
            """In place of the camera's RAM."""
            read.append(address)
            return in_slot

        result = self.lib.canon_start_decide(ctypes.byref(camera), ctypes.byref(self.known), self.WORD(word), self.LOAD(load))
        self.assertLessEqual(set(read), {SLOT})
        return result, loads

    def test_canon_starts_with_the_programs_loaded_and_also_when_they_are_late(self):
        data = self.camif_loader()
        for loaded in (1, 0):
            self.assertEqual(self.decide(data, loaded=loaded),
                             (SLOT, [(FIRMWARE["camif_fixup"], FIRMWARE["camif_status"])]))

    def test_a_function_that_is_missing_changed_or_there_twice_stops_the_start(self):
        for name, at, code in zip(("prepare", "called", "status"), (PREPARE, CALLED, STATUS), self.codes):
            with self.subTest(name=name):
                changed = self.camif_loader()
                changed[at + 8] ^= 1
                self.assertEqual(self.decide(changed), (0, []))
                missing = self.camif_loader()
                missing[at : at + len(code)] = bytes(len(code))
                self.assertEqual(self.decide(missing), (0, []))
                if name != "called":  # that one is where the call leads, a second one elsewhere does not matter
                    twice = self.camif_loader()
                    twice[at + 0x40000 : at + 0x40000 + len(code)] = code
                    self.assertEqual(self.decide(twice), (0, []))

    def test_a_slot_without_the_address_of_our_file_is_not_the_one_in_use(self):
        data = self.camif_loader()
        for in_slot in (0, FILE, MAIN + 1, 0xFFFFFFFF):
            with self.subTest(in_slot=hex(in_slot)):
                self.assertEqual(self.decide(data, in_slot=in_slot), (0, []))
        data[PLACE] ^= 1
        self.assertEqual(self.decide(data), (0, []))

    def load(self, answers, polls):
        """The answers of the loader's status function in turn; the last one stays."""
        calls = []

        def status():
            """In place of the loader's function that tells whether the copy is done."""
            calls.append("status")
            return answers[min(calls.count("status"), len(answers)) - 1]

        result = self.lib.canon_start_load_camif(self.PREPARED(lambda: calls.append("prepare")), self.STATUS(status), polls)
        self.assertEqual(calls[0], "prepare")
        self.assertEqual(calls.count("prepare"), 1)
        return result, len(calls) - 1

    def test_camif_is_loaded_once_and_waited_for(self):
        self.assertEqual(self.load([0], 5), (1, 1))
        self.assertEqual(self.load([1, 1, 0xFFFFFFFF, 0], 5), (1, 4))

    def test_the_wait_for_camif_has_an_end(self):
        for answer in (1, 0xFFFFFFFF):
            self.assertEqual(self.load([answer], 1000), (0, 1000))
        self.assertEqual(self.load([1, 1, 0], 2), (0, 2))


def code_of(path):
    """An assembler file without the remarks that have lines of their own."""
    return re.sub(r"^ */\*.*?\*/\n", "", path.read_text(), flags=re.S | re.M)


def plain(text):
    """The start code of an image for one firmware."""
    parts = re.split(r"\.ifdef FW_FIRMWARE_TABLES\n(.*?)\.endif\n", text, flags=re.S)
    return "".join(part.partition(".else\n")[2] if n % 2 else part for n, part in enumerate(parts))


class HandoffSourceTests(unittest.TestCase):
    """Both handoff.S: only the firmware guard leads to Canon, a damaged image and a missing answer still stop."""

    def setUp(self):
        """Reads both files without their remarks."""
        self.sources = [code_of(p / "handoff.S") for p in (SRC, XPAN / "resident")]

    def test_only_a_wrong_firmware_leads_to_canon(self):
        for text in self.sources:
            entry = text.split(".section .resident")[0]
            self.assertEqual(entry.count(" bne canon_start\n"), 1)
            self.assertEqual(entry.count(" canon_start\n"), 2)  # the other one: Canon's code differs, no dump (test_no_dump.py)
            entry = plain(entry)  # an image for several firmwares: test_firmware_tables.py
            self.assertIn(" ldr r3, =FW_SIGNATURE\n cmp r2, r3\n bne canon_start\n", entry)
            self.assertEqual(entry.split("ldr r0, =FW_MAIN_START")[0].count("bne stage0_fail"), 2)

    def test_both_builds_have_the_same_way_back(self):
        first, second = (plain(text).split("\ncanon_start:\n")[1].split(".ltorg")[0] for text in self.sources)
        self.assertEqual(first, second)
        self.assertTrue(first.startswith(" mrc p15, 0, r0, c0, c0, 5\n ands r0, r0, #15\n bne stage0_fail\n"))
        self.assertTrue(first.endswith(
            " ldr r0, =FW_ROM_BASE\n ldr r1, =FW_MAIN_START\n ldr r2, =FW_SECONDARY_SLOT\n mov r3, r8\n"
            " blx canon_start_prepare\n mov sp, r9\n cmp r0, #0\n beq stage0_fail\n"
            " mov r1, r0\n ldr r0, =(FW_MAIN_START+1)\n str r0, [r1]\n dmb sy\n bx r0\n"))

    def test_the_search_runs_from_the_loaded_file(self):
        for script in (SRC / "handoff.ld", XPAN / "resident" / "handoff.ld"):
            text = script.read_text()
            self.assertIn(".entry : { KEEP(*(.entry)) *(.entry_text) *(.entry_rodata) *start_message.o(.text .text.* .rodata .rodata.*) "
                          "KEEP(*(.start_part_end)) }", text)
            for name in ("canon_start_prepare", "canon_start_known"):
                self.assertIn(f"{name} >= ADDR(.entry) && {name} < _resident_load", text)

    def test_the_way_back_waits_as_long_as_the_normal_start(self):
        self.assertIn(f"#define CAMIF_POLLS {FIRMWARE['camif_poll_budget']}u ", (SRC / "canon_start.c").read_text())


if __name__ == "__main__":
    unittest.main()
