"""The text on the camera's screen when R Mod does not start (src/r5_221/start_message.c), on an invented boot loader."""
import ctypes
import dataclasses
from pathlib import Path
import random
import re
import struct
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
for _path in (ROOT / "tools", ROOT / "tests"):
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import firmware_tables as ft  # noqa: E402
import test_firmware_tables as tables  # noqa: E402
from test_firmware_tables import CAUSE, FIRMWARE, HOME_ROM, IMAGE, ROM, SRC  # noqa: E402

HEADER, SOURCE = (SRC / "start_message.h").read_text(), (SRC / "start_message.c").read_text()
VALUES = {name: int(value, 16 if value.startswith("0x") else 10)
          for name, value in re.findall(r"#define (S\w+) (0x[0-9A-F]+|\d+)u\b", HEADER)}
PIECES = [(int(a, 16), int(b, 16)) for a, b in re.findall(r"\{(0x\w+)u, (0x\w+)u\}, /\*", SOURCE)]
PART, PART_BYTES = 0x7A94, VALUES["SCREEN_PART_BYTES"]
WIDTH, HEIGHT = VALUES["SCREEN_WIDTH"], VALUES["SCREEN_HEIGHT"]
AS_USUAL, LATE, HERE = range(3)
WHITE, BLACK = 0xFF80, 0x0080

SHIM = r"""
#include <string.h>
#include "start_message.h"
#define PICTURE_WORDS (SCREEN_WIDTH * SCREEN_HEIGHT)
static struct screen_memory memory;
struct screen_memory *screen_test_memory = &memory;
static unsigned short picture[PICTURE_WORDS];
static unsigned units[16], steps_done[64], count, broken, late, reads;
enum { CLEAN = 1, RENEW, PICTURE, READ_SIDE, SET_SIDE, ON, OFF, WAIT };
static void step(unsigned what) { if (count < 64u) steps_done[count++] = what; }
/* +4 serial state, +0x18 its data, controller command, data, state */
volatile unsigned *screen_test_unit(unsigned address)
{
    static unsigned dummy;
    switch (address) {
    case SCREEN_UNIT + 4u: reads++; if (!broken) units[0] &= ~1u; else units[0] |= 1u; return &units[0];
    case SCREEN_UNIT + 0x18u: units[5]++; return &units[1];
    case SCREEN_CONTROLLER + 0x6Cu: units[6]++; return &units[2];
    case SCREEN_CONTROLLER + 0x70u: units[7]++; return &units[3];
    case SCREEN_CONTROLLER + 0x74u: reads++; units[4] = broken == 1u ? 10u : late ? (late--, 0u) : broken ? 0u : 5u; return &units[4];
    default: dummy = 0xBADu; units[8]++; return &dummy;
    }
}
static void wait_us(unsigned us) { step(WAIT); steps_done[63] = us; }
static void picture_set(unsigned where, unsigned one) { step(where == SCREEN_PICTURE && one == 1u ? PICTURE : 99u); }
static unsigned side_read(void) { step(READ_SIDE); return 7u; }
static void side_set(unsigned side) { step(side == 7u ? SET_SIDE : 99u); }
static void on(void) { step(ON); (void)screen_command_send(0x29u); }
static void off(void) { step(OFF); }
static void clean(const volatile void *from, unsigned bytes)
{
    step(from == picture && bytes == sizeof picture ? CLEAN : from == &memory && bytes == sizeof memory ? CLEAN + 100u : 99u);
}
static void renew(void) { step(RENEW); }
static void bind(struct screen_steps *steps, struct screen_memory *m)
{
    m->wait = wait_us;
    *steps = (struct screen_steps){picture_set, side_read, side_set, on, off};
}
static const struct screen_machine machine = {picture, &memory, clean, renew, bind};
void reset(unsigned how_broken, unsigned how_late)
{
    memset(&memory, 0xA5, sizeof memory); memset(picture, 0x33, sizeof picture); memset(units, 0, sizeof units);
    memset(steps_done, 0, sizeof steps_done); count = 0u; broken = how_broken; late = how_late; reads = 0u; memory.wait = wait_us;
}
void show(unsigned cause, unsigned ending, const unsigned *image, const struct firmware_image *facts, const unsigned *rom)
{
    struct start_message m;
    m.cause = (enum firmware_start_cause)cause; m.ending = (enum start_message_ending)ending;
    start_message_read(&m, image, facts, rom);
    start_message_show(&m, &machine, rom);
}
const unsigned short *the_picture(void) { return picture; }
const unsigned *the_steps(void) { return steps_done; }
const unsigned *the_units(void) { return units; }
unsigned the_reads(void) { return reads; }
struct screen_memory *the_memory(void) { return &memory; }
void ready(void) { memory.stuck = 0u; }
unsigned stuck(void) { return memory.stuck; }
const volatile unsigned *the_part(void) { return memory.part; }
"""
CLEAN, RENEW, PICTURE, READ_SIDE, SET_SIDE, ON, OFF, WAIT = range(1, 9)
SHOWN = [CLEAN, CLEAN + 100, RENEW, PICTURE, READ_SIDE, SET_SIDE, ON]


def forged(data: bytes, wanted: int) -> bytes:
    """The four bytes that have to follow so that the CRC-32 of all is the wanted one"""
    table = [zlib.crc32(bytes([n]), 0xFFFFFFFF) ^ 0xFFFFFFFF for n in range(256)]
    state = wanted ^ 0xFFFFFFFF
    for _ in range(4):
        n = next(n for n in range(256) if table[n] >> 24 == state >> 24)
        state = (state ^ table[n]) << 8 & 0xFFFFFFFF | n
    return struct.pack("<I", state ^ zlib.crc32(data) ^ 0xFFFFFFFF)


def with_screen_steps(rom: bytes, at: int = PART, wrong: int | None = None) -> bytes:
    """An invented boot loader in which our code finds the steps: random bytes with the right checksum"""
    rom = bytearray(rom)
    struct.pack_into("<I", rom, VALUES["SCREEN_UNIT_ENTRY"], VALUES["SCREEN_UNIT"])
    struct.pack_into("<2I", rom, at + VALUES["SCREEN_ON"], VALUES["SCREEN_ENTRY"], VALUES["SCREEN_ENTRY_NEXT"])
    end = at + sum(PIECES[-1])
    pieces = b"".join(rom[at + start : at + start + size] for start, size in PIECES)
    rom[end - 4 : end] = forged(pieces[:-4], VALUES["SCREEN_PART_CRC32"])
    if wrong is not None:
        rom[at + wrong] ^= 1
    return bytes(rom)


STEPS_HOME, STEPS_ROM = with_screen_steps(HOME_ROM), with_screen_steps(ROM)
SCREEN_FIRMWARE = tables.invented(STEPS_ROM)
LETTERS = [tuple(int(v, 16) for v in m) for m in re.findall(
    r"\{(0x\w\w), (0x\w\w), (0x\w\w), (0x\w\w), (0x\w\w)\}", SOURCE)]
SIGNS = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789. ", LETTERS))


class Screen(unittest.TestCase):
    """start_message.c, compiled for the PC with invented units and an invented boot loader."""

    @classmethod
    def setUpClass(cls):
        """Compiles it with the invented units."""
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        shim = Path(tmp.name) / "shim.c"
        shim.write_text(SHIM)
        cls.c = c = tables.build_library(tmp.name, "firmware_table.c", "start_message.c", str(shim))
        c.the_picture.restype = ctypes.POINTER(ctypes.c_ushort * (WIDTH * HEIGHT))
        c.the_steps.restype = ctypes.POINTER(ctypes.c_uint * 64)
        c.the_units.restype = ctypes.POINTER(ctypes.c_uint * 16)
        c.the_part.restype = ctypes.POINTER(ctypes.c_ubyte * PART_BYTES)
        c.the_memory.restype = ctypes.c_void_p
        c.screen_part_copy.argtypes = [ctypes.c_void_p] * 2
        c.screen_part_find.argtypes = [ctypes.c_char_p, ctypes.c_uint]
        c.show.argtypes = [ctypes.c_uint] * 2 + [ctypes.c_void_p] * 3

    def show(self, cause, ending=AS_USUAL, rom=STEPS_ROM, data=None, broken=0, model=tables.MODEL):
        """(the steps, the lines on the screen)"""
        data = IMAGE + tables.tables([(SCREEN_FIRMWARE, tables.DIFFERENCES)]) if data is None else data
        memory = ctypes.create_string_buffer(data + bytes(4096), len(data) + 4096)
        camera = ctypes.create_string_buffer(rom + struct.pack("<I", model), len(rom) + 4)
        at = ctypes.addressof(memory)
        self.c.reset(broken, 0)
        self.c.show(cause, ending, at, at + tables.START_BYTES - tables.FACTS, camera)
        self.assertEqual(memory.raw, data + bytes(4096), "the message wrote into the file")
        steps = list(self.c.the_steps().contents)
        self.wait = steps[63]
        return [s for s in steps[:63] if s], self.read()

    def read(self):
        """Reads the picture as a person does: rows of points that are signs of the letter table"""
        points = bytes(self.c.the_picture().contents)
        points = struct.unpack(f"<{WIDTH * HEIGHT}H", points)
        if set(points) == {0x3333}:
            return None
        self.assertLessEqual(set(points), {WHITE, BLACK})
        rows = [points[y * WIDTH : (y + 1) * WIDTH] for y in range(HEIGHT)]
        for y, row in enumerate(rows):
            self.assertNotIn(WHITE, row[:36] + row[-24:], f"row {y}: into the border")
        self.assertNotIn(WHITE, [p for row in rows[:40] + rows[-10:] for p in row])
        lines, y = [], 0
        while y < HEIGHT:
            if WHITE not in rows[y]:
                y += 1
                continue
            for size in (6, 5, 4):
                text = ""
                for x in range(36, WIDTH - 6 * size, 6 * size):
                    if y + 7 * size > HEIGHT:
                        break
                    sign = tuple(sum((rows[y + r * size][x + c * size] == WHITE) << r for r in range(7)) for c in range(5))
                    text += next((s for s, bits in SIGNS.items() if bits == sign), "?")
                if text and "?" not in text:
                    lines.append(text.rstrip())
                    y += 7 * size
                    break
            else:
                self.fail(f"row {y}: no letters")
        return lines


class Text(Screen):
    """What stands on the screen, read back from the drawn picture."""
    WANTED = {
        "FILE_DAMAGED": ["S1  PROGRAM FILE IS DAMAGED.", "COPY AUTOEXEC.BIN AGAIN."],
        "UNKNOWN": ["S2  FIRMWARE NOT SUPPORTED.", "USE A FILE THAT SUPPORTS IT."],
        "LOADER_UNKNOWN": ["S3  BOOT LOADER NOT SUPPORTED.", "USE A FILE THAT SUPPORTS IT."],
        "CHECK_FAILED": ["S5  SYSTEM CHECK FAILED.", "SEE USAGE.MD IN R MOD DOCS."],
        "TABLE_DAMAGED": ["S6  FIRMWARE IS SUPPORTED.", "ITS ADDRESS TABLE IS DAMAGED.", "COPY AUTOEXEC.BIN AGAIN."],
        "TABLES_MISSING": ["S7  ADDRESS TABLES ARE MISSING.", "COPY OR BUILD THE FILE AGAIN."],
        "TABLES_OF_ANOTHER_IMAGE": ["S9  TABLE DOES NOT MATCH.", "BUILD THE FILE AGAIN."],
        "OTHER_CAMERA": ["S10 CAMERA NOT SUPPORTED.", "USE A FILE FOR THIS CAMERA."],
    }
    ENDINGS = (["CAMERA STARTS NOW AS USUAL."], ["IF THE SCREEN STAYS DARK", "TAKE OUT BATTERY AND CARD."],
               ["THE CAMERA CANNOT START.", "TAKE OUT BATTERY AND CARD."])

    def last(self, firmware="1.2.3", loader="0.99", rom=STEPS_ROM):
        """What the last lines say."""
        return [f"FIRMWARE {firmware} {tables.checksum(rom):08X}", f"BOOT LOADER {loader} {zlib.crc32(rom[:tables.LOADER_BYTES]):08X}"]

    def test_every_cause_has_one_code_and_its_own_text(self):
        self.assertEqual(set(self.WANTED), set(CAUSE) - {"STARTS", "START_PART_DAMAGED"})
        for name, text in self.WANTED.items():
            self.assertEqual(int(text[0][1:3]), CAUSE[name], "the code on the screen is the number of the cause")
            _, lines = self.show(CAUSE[name])
            crc = [lines.pop(-3)] if name == "TABLE_DAMAGED" else []
            model = [f"CAMERA MODEL {tables.MODEL:08X}"] if name in ("UNKNOWN", "OTHER_CAMERA") else []
            with self.subTest(cause=name):
                self.assertEqual(lines, ["R MOD NOT STARTED", *text, *self.ENDINGS[0], *self.last(), *model])
                self.assertEqual(len(crc), name == "TABLE_DAMAGED")

    def test_the_number_of_the_camera_model_changes_only_the_words_for_an_unknown_firmware(self):
        for model, name, text in ((tables.MODEL, "UNKNOWN", f"{tables.MODEL:08X}"), (0, "UNKNOWN", "UNKNOWN"),
                                  (0xFFFFFFFF, "UNKNOWN", "UNKNOWN"), (0x80000421, "OTHER_CAMERA", "80000421")):
            with self.subTest(model=model):
                lines = self.show(CAUSE["UNKNOWN"], model=model)[1]
                self.assertEqual((lines[1:3], lines[-1]), (self.WANTED[name], "CAMERA MODEL " + text))
        for name in set(self.WANTED) - {"UNKNOWN", "OTHER_CAMERA"}:
            self.assertEqual(self.show(CAUSE[name], model=0x80000421), self.show(CAUSE[name]), name)

    def test_the_codes_are_explained_in_the_docs(self):
        usage = (ROOT / "docs" / "usage.md").read_text(encoding="utf-8").upper()
        for name, text in self.WANTED.items():
            self.assertTrue(f"| S{CAUSE[name]} | {' '.join(text)[4:].split('.')[0]}." in usage, name)

    def test_the_endings(self):
        for ending, text in enumerate(self.ENDINGS):
            self.assertEqual(self.show(CAUSE["UNKNOWN"], ending)[1][3:-3], text)

    def test_a_damaged_table_with_both_checksums(self):
        data = bytearray(IMAGE + tables.tables([(SCREEN_FIRMWARE, tables.DIFFERENCES)]))
        table = len(IMAGE) + tables.HEAD + tables.ROW + 3 * 4
        wanted = zlib.crc32(data[table : table + 8])
        data[table] ^= 1
        _, lines = self.show(CAUSE["TABLE_DAMAGED"], data=bytes(data))
        self.assertEqual(lines[-3:], [f"TABLE CRC WANTED {wanted:08X} FOUND {zlib.crc32(data[table : table + 8]):08X}", *self.last()])

    def test_versions(self):
        data = IMAGE + tables.tables([
            (dataclasses.replace(SCREEN_FIRMWARE, firmware="12.0.99", program_crc32=1, boot_loader="10.20"), tables.DIFFERENCES)])
        self.assertEqual(self.show(CAUSE["CHECK_FAILED"], data=data)[1][-2:], self.last("UNKNOWN", "10.20"))
        long = dataclasses.replace(SCREEN_FIRMWARE, firmware="12.0.99")
        self.assertEqual(self.show(CAUSE["CHECK_FAILED"], data=IMAGE + tables.tables([(long, tables.DIFFERENCES)]))[1][-2:],
                         self.last("12.0.99"))
        # no list, or a damaged one: only the firmware of the image itself is known
        for data in (IMAGE, IMAGE + b"ABCD" * 64):
            self.assertEqual(self.show(CAUSE["FILE_DAMAGED"], data=data)[1][-2:], self.last("UNKNOWN", "UNKNOWN"))
            self.assertEqual(self.show(CAUSE["CHECK_FAILED"], data=data, rom=STEPS_HOME)[1][-2:],
                             self.last(ft.HOME, "UNKNOWN", STEPS_HOME))

    def test_lines_fit_and_every_sign_exists(self):
        texts = re.findall(r'return "(S\d[^"]*)"|return "([A-Z][^"]*\.)";', SOURCE)
        self.assertEqual(len(texts), len(self.WANTED) + 3)
        for line in "\\n".join(a or b for a, b in texts).split("\\n"):
            self.assertLessEqual(len(line), 32, line)
            self.assertLessEqual(set(line), set(SIGNS), line)
        self.assertEqual((len(LETTERS), len(SIGNS), len(set(LETTERS))), (38, 38, 38))


class Showing(Screen):
    """The order of the steps, and what happens when something is missing or does not answer."""

    def test_the_order_and_the_time(self):
        self.assertEqual(self.show(CAUSE["UNKNOWN"])[0], [*SHOWN, WAIT, WAIT, OFF])
        self.assertEqual(self.wait, 4000000)
        self.assertEqual(self.show(CAUSE["UNKNOWN"], LATE)[0], [*SHOWN, WAIT, WAIT, OFF])
        self.assertEqual(self.show(CAUSE["UNKNOWN"], HERE)[0], SHOWN, "the text stays when the camera cannot start")

    def test_a_unit_that_never_answers(self):
        for ending in (AS_USUAL, HERE):
            self.assertEqual(self.show(CAUSE["UNKNOWN"], ending, broken=1)[0], [*SHOWN, OFF])

    def test_nothing_is_done_when_the_steps_are_not_there_as_known(self):
        wrong = [ROM, *(with_screen_steps(ROM, wrong=start + n) for start, size in PIECES for n in (0, size - 1))]
        for n, rom in enumerate(wrong):
            with self.subTest(n=n):
                self.assertEqual(self.show(CAUSE["UNKNOWN"], rom=rom), ([], None))
                self.assertEqual(set(self.c.the_part().contents), {0xA5})
                self.assertEqual(set(self.c.the_units().contents), {0})

    def test_where_the_steps_lie(self):
        size = tables.LOADER_BYTES
        find = lambda rom, size=size: self.c.screen_part_find(rom[: tables.LOADER_BYTES], size)
        for at in (4, PART - 4, PART, 0x60000, size - PART_BYTES):
            self.assertEqual(find(with_screen_steps(ROM, at)), at)
        self.assertEqual(find(with_screen_steps(ROM, PART + 2)), 0, "it loads words")
        self.assertEqual(find(with_screen_steps(with_screen_steps(ROM), 0x20000)), 0, "twice")
        self.assertEqual(find(STEPS_ROM, VALUES["SCREEN_UNIT_ENTRY"] + 3), 0)
        unit = bytearray(STEPS_ROM)
        unit[VALUES["SCREEN_UNIT_ENTRY"]] ^= 1
        self.assertEqual(find(bytes(unit)), 0, "another serial unit")

    def test_the_copy_with_our_four_functions(self):
        part = STEPS_ROM[PART : PART + PART_BYTES]
        self.c.reset(0, 0)
        self.c.screen_part_copy(self.c.the_memory(), ctypes.create_string_buffer(part, len(part)))
        copy, changed = bytes(self.c.the_part().contents), set()
        for name, ours in (("SERIAL_SEND", "screen_serial_send"), ("COMMAND_SEND", "screen_command_send"),
                           ("COMMAND_SEND_2", "screen_command_send"), ("DATA_SEND", "screen_data_send")):
            at = VALUES["SCREEN_" + name]
            jump, distance = struct.unpack_from("<2H", copy, at)
            self.assertEqual((jump, distance & 0xF000), (0xF8DF, 0xF000))  # ldr.w pc, [pc, #distance]
            word = (at + 4 & ~3) + (distance & 0xFFF)
            address = ctypes.cast(getattr(self.c, ours), ctypes.c_void_p).value & 0xFFFFFFFF
            self.assertEqual(struct.unpack_from("<I", copy, word)[0], address, name)
            changed |= {*range(at, at + 4), *range(word, word + 4)}
        self.assertEqual([n for n in range(PART_BYTES) if copy[n] != part[n] and n not in changed], [])

    def test_the_memory_areas_do_not_touch(self):
        base, memory = 0x800000, VALUES["START_MESSAGE_MEMORY"]
        picture = range(VALUES["SCREEN_PICTURE"], VALUES["SCREEN_PICTURE"] + WIDTH * HEIGHT * 2)
        self.assertLess(picture.stop, base)
        self.assertEqual(memory, base + ft.MESSAGE_MEMORY)
        self.assertEqual(memory % 32, 0)


class Units(Screen):
    """Our four functions: a unit gets a limited time, and after that nothing any more"""
    def ready(self, broken=0, late=0):
        """Starts again. broken: a unit never answers; late: it answers after this many looks."""
        self.c.reset(broken, late)
        self.c.ready()

    def units(self):
        """The registers as they are now."""
        return list(self.c.the_units().contents)

    def test_words_on_the_serial_line(self):
        self.ready()
        self.c.screen_serial_send(0, (ctypes.c_uint * 3)(5, 6, 7), 3)
        self.assertEqual((self.units()[1], self.units()[5], self.c.stuck()), (7, 3, 0))
        self.ready(broken=1)
        self.c.screen_serial_send(0, (ctypes.c_uint * 3)(5, 6, 7), 3)
        self.assertEqual((self.units()[5], self.c.stuck()), (0, 1))

    def test_a_command_and_data_for_the_panel(self):
        self.ready(late=9)
        self.assertEqual(self.c.screen_command_send(0x29), 0)
        self.c.screen_data_send(0x55)
        self.assertEqual((self.units()[2:4], self.c.stuck()), ([0x29, 0x55], 0))
        self.ready(broken=2)  # room, but never sent
        self.c.screen_command_send(0x29)
        self.assertEqual((self.units()[6], self.c.stuck()), (1, 1))

    def test_after_the_first_failure_every_unit_is_left_alone(self):
        self.ready(broken=1)
        self.c.screen_command_send(0x29)
        reads = self.c.the_reads()
        self.assertEqual((self.units()[6], self.c.stuck()), (0, 1))
        self.c.screen_command_send(0x29)
        self.c.screen_data_send(1)
        self.c.screen_serial_send(0, (ctypes.c_uint * 1)(5), 1)
        self.assertEqual((self.units()[5:9], self.c.the_reads()), ([0] * 4, reads))


if __name__ == "__main__":
    unittest.main()
