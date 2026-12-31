"""A camera for the host tests of --calm-edges: the C files compiled for this computer, and as much of Canon as they read and call.

Its memory is a list of words, so a test sets any of them. Its GUI makes a dialog from the table and the text that a real one would
read, and the test gives the files of its card."""
import ctypes as C
import math
from pathlib import Path
import subprocess
import sys
import tempfile

MODULE = Path(__file__).resolve().parents[1]
ROOT = MODULE.parents[2]
SRC, INC = MODULE / "src", MODULE / "inc"
for _path in (ROOT / "tools", MODULE / "tools", MODULE.parent / "xpan" / "tools"):  # the last one: host_cc.py
    if str(_path) not in sys.path:
        sys.path.insert(0, str(_path))

import calm_edges as ce  # noqa: E402
import canon_names  # noqa: E402
from calm_edges_choice_host import CHOICE_HOST  # noqa: E402
from host_cc import find_host_cc  # noqa: E402

HOST = r"""
#include <string.h>
#include "calm_edges_camera.h"
#include "calm_edges_screen_canon.h"
#include "calm_edges_log_canon.h"
#define SLOTS 65536u
static struct { uint32_t at, value, used; } word[SLOTS];
uint32_t host_clock, host_on = 1u, host_writes, host_wrong, host_spare = 25u, host_refuse, host_dialog, host_slow, ce_host_stack;
char host_text[64];
static uint32_t dialogs, asked;
static ce_call run, stop;
static ce_handler event;
static char anchor;
static void swap(uint32_t at);
static uint32_t slot(uint32_t at)
{
    uint32_t i = at * 2654435761u >> 16;
    while (word[i].used && word[i].at != at) i = (i + 1u) % SLOTS;
    return i;
}
void host_put(uint32_t at, uint32_t value) { uint32_t i = slot(at); word[i].at = at; word[i].value = value; word[i].used = 1u; }
uint32_t ce_host_read(uint32_t at)
{
    if (at == CANON_MICROSECOND_TIMER) return ~(host_clock += host_slow);
    swap(at);
    return word[slot(at)].value;
}
unsigned root_mod_active(void) { return host_on; }
/* An address of ours is 32 bits in the camera and more here */
static void *whole(uint32_t low) { return &anchor + (int32_t)(low - (uint32_t)(uintptr_t)&anchor); }
static void put(uint32_t at, uint32_t value) { host_writes++; host_wrong += at != CANON_DIALOG_TABLE; host_put(at, value); }
static uint32_t count(uint32_t queue, uint32_t *messages) { (void)queue; *messages = host_spare; return 0u; }
static uint32_t timer(uint32_t ms, ce_call r, ce_call c, uint32_t request)
{
    host_wrong += run != 0 || ms != 10u;
    if (host_refuse & 1u) return 1u;
    run = r, stop = c, asked = request;
    return 0x100u;
}
void host_gui(uint32_t gone) { ce_call now = gone ? stop : run; run = stop = 0; if (now) now(0u, asked); }
static uint32_t create(uint32_t a, uint32_t b, ce_handler handler, uint32_t number, uint32_t context)
{
    const uint32_t from = ce_host_read(CANON_DIALOG_TABLE), *table = whole(from);
    host_wrong += a || b || context || from == CANON_DIALOGS || number != table[0] || host_dialog;
    if (host_refuse & 2u) return 1u;
    const uint32_t *text = whole(from + table[number]), end = text[0] == 1u && text[1] == 0x20001u ? 80u : 0u;
    for (uint32_t i = 19u; i < end; ++i)
        if ((text[i] & 0xFFFFFFu) == (0x09u << 8 | 2u << 16) && text[i] >> 24) {
            memcpy(host_text, &text[i + 1u], text[i] >> 24);
            break;
        }
    host_dialog = 0xA00000u + 0x100u * ++dialogs;
    host_put(host_dialog, ce_host_read(CANON_DIALOG_TAG));
    host_put(host_dialog + 8u, number);
    host_put(host_dialog + 0x54u, (uint32_t)(uintptr_t)handler);
    event = handler;
    return host_dialog;
}
static void destroy(uint32_t dialog)
{
    host_wrong += dialog != host_dialog;
    host_put(dialog, 0u);
    host_dialog = 0u;
    host_text[0] = 0;
}
uint32_t host_event(uint32_t what, uint32_t argument) { return event(host_dialog, 0u, what, 0u, argument); }
void host_close(void) { if (host_dialog) destroy(host_dialog); }
static void one(uint32_t dialog) { host_wrong += dialog != host_dialog; }
static void two(uint32_t dialog, uint32_t value) { host_wrong += dialog != host_dialog || value > 1u; }
const struct ce_screen_api ce_screen_api = {put, count, timer, create, two, two, one, one, destroy};
#if CE_LOG
static int32_t (*card_open)(const char *, uint32_t), (*card_write)(int32_t, const char *, uint32_t);
uint32_t host_there = 1u, host_error, host_busy, host_closed, host_maps, host_card_calls, host_open_files, host_at, host_refused, host_held;
enum { MOUNT = 1, OPEN, MAP, WRITE, CLOSE, FLUSH, UNMAP };
static uint32_t idle(void) { return !host_busy && !ce_host_read(CANON_RECORDING_STATE); }
/* No call may begin while the camera records. During the call of the kind host_at a clip begins, once */
static uint32_t card(uint32_t kind)
{
    ++host_card_calls;
    host_wrong += !idle();
    if (host_at == kind) host_at = 0u, host_put(CANON_RECORDING_STATE, 3u);
    return host_refused == kind;
}
void host_card(void *o, void *w) { card_open = (int32_t (*)(const char *, uint32_t))o; card_write = (int32_t (*)(int32_t, const char *, uint32_t))w; }
static int32_t mount(const char *drive) { (void)card(MOUNT); host_wrong += strcmp(drive, "B:/") != 0; return host_there ? 1 : 0; }
static int32_t made(const char *path, uint32_t mode)
{
    (void)card(OPEN);
    const int32_t file = card_open(path, mode);
    host_open_files += file >= 3;
    return file;
}
static int32_t map(uint32_t *bus, uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one_)
{
    host_wrong += zero || one_ != 1u || (address & 63u) || bytes > 4096u;
    if (host_at == MAP) host_at = 0u, host_put(CANON_RECORDING_STATE, 3u);
    ++host_maps, bus[0] = address, bus[1] = 0u;
    return 0;
}
static int32_t give(int32_t file, uint32_t unused, uint32_t low, uint32_t high, uint32_t bytes)
{
    host_wrong += unused || high || host_maps != 1u || !host_there;
    (void)card(WRITE);
    return card_write(file, whole(low), bytes);
}
static int32_t unmap(uint32_t address, uint32_t bytes, uint32_t zero, uint32_t one_)
{
    (void)address; (void)bytes; (void)zero; (void)one_;
    if (host_at == UNMAP) host_at = 0u, host_clock += host_held; /* the worker is held up here, once */
    --host_maps;
    return 0;
}
static int32_t closed(int32_t file) { (void)file; ++host_closed, --host_open_files; return card(CLOSE) ? -1 : 0; }
static int32_t flushed(const char *drive) { (void)drive; return card(FLUSH) ? -1 : 0; }
static uint32_t error(void) { return host_error; }
const struct ce_log_api ce_log_api = {idle, mount, made, map, give, unmap, closed, flushed, error};
#endif
/* One movie picture: Canon reads the angle, and later has the 12 words */
void host_picture(uint32_t frame, int32_t up, int32_t side, uint32_t later, int32_t *matrix)
{
    calm_edges_angle_receive(frame, up, side);
    host_clock += later;
    calm_edges_words_receive(frame, matrix);
}
/* The calculation alone, with a picture whose half width is out. The hook never gives it such a one: ce_area_find() has looked at it before */
uint32_t host_calculate_without_room(int32_t *matrix, int32_t *word)
{
    static struct calm_edges state;
    struct calm_edges_words words;
    struct calm_edges_picture picture = {.frame = 1u, .period = 33367u, .active = 1u, .focal = 35u, .limit = {20, 20}, .output = {0u, 1500u}, .source = {2900u, 1600u}, .matrix = matrix};
    const uint32_t answer = calm_edges_picture_calculate(&state, &picture, &words);
    word[0] = words.word[0], word[1] = words.word[1];
    return answer;
}
"""
OPEN = C.CFUNCTYPE(C.c_int32, C.c_char_p, C.c_uint32)
WRITE = C.CFUNCTYPE(C.c_int32, C.c_int32, C.POINTER(C.c_char), C.c_uint32)
TICK, PERIOD = 20_000, 33_367  # us
CONDITIONS = 21  # words in struct ce_conditions
MOUNT, OPENS, MAP, WRITES, CLOSE, FLUSH, UNMAP = range(1, 8)  # Camera.number("at"): a clip begins during this call; UNMAP: .held us go by in it
TASK, STACK, STACK_FREE, STACK_NEVER = 0x5000, 0x60000, 752, 528  # Canon's record of the task EIS, its stack, and what is free in it
BLOCK = canon_names.NAMES["MOTION_BLOCK"].number
ROWS = 0xE1000000
WIDE = {"focal": 24, "name": b"RF24-105mm F4 L IS USM", "model": 0x1234}
MEASURED = {"focal": 35, "name": b"RF35mm F1.8 MACRO IS STM", "model": 0x1111}


class Camera:
    """An EOS R5 in standby of a movie mode, with a lens on it and Digital IS on Calm Edges. chosen=False: on Canon's Enhanced."""

    cache: dict = {}
    tmp = tempfile.TemporaryDirectory(prefix="r5-calm-edges-")

    def __init__(self, choice=ce.ON, lens=MEASURED, chosen=True, **words):
        if choice not in self.cache:
            out = Path(self.tmp.name) / f"{choice}.so"
            host = out.with_suffix(".c")
            host.write_text(HOST + CHOICE_HOST)
            subprocess.run([find_host_cc(), "-shared", "-fPIC", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", ce.define(choice),
                            "-I", str(SRC), "-I", str(INC), str(host), *(str(path) for path, _ in ce.c_sources(choice)), "-o", str(out)],
                           check=True)
            self.cache[choice] = out.read_bytes()
        copy = tempfile.NamedTemporaryFile(dir=self.tmp.name, suffix=".so", delete=False)  # own state for each camera
        copy.write(self.cache[choice])
        copy.close()
        self.lib = C.CDLL(copy.name)
        self.log = choice == ce.LOG
        self.frame, self.next, self.up, self.side, self.gui = 1000, 0, 0.0, 0.0, True
        self.files, self.handles, self.opened, self.fails = {}, {}, [], []
        self.time = 0
        self.period = PERIOD  # us from picture to picture; Canon's own number for it is DIGITAL_IS_PERIOD
        self.pictures = []  # (Canon's words, the words after us)
        self.shown = []     # every new line on the screen
        self.put(MOTION_CLOCK=1, DIGITAL_IS=4, DRIVE_MODE=2, DIGITAL_IS_PERIOD=PERIOD, GUI_SETTINGS=0x10000, LIVE_VIEW_DIALOG=0x9000,
                 GUI_TIMERS=0x9100, DIALOG_TAG=0x474F4944, DIALOG_TABLE=canon_names.NAMES["DIALOGS"].number,
                 **{"DIGITAL_IS_UP+12": 1, "DIGITAL_IS_SIDE+12": 1, "DIGITAL_IS_LIMITS": 26, "DIGITAL_IS_LIMITS+4": 26})
        self.lib.host_put(0x10000 + 0x1F8, 0x14)
        self.lib.host_put(0x10000 + 0x1C48, 2)
        if chosen:
            self.lib.ce_choice_set(1)
        self.stack()
        for step in range(200):
            self.lib.host_put(canon_names.NAMES["DIGITAL_IS_LEAKS"].number + 4 * step, 0x5A0000 | (65535 - step // 4))
        dialogs, model = canon_names.NAMES["DIALOGS"].number, 0xE0E40000
        self.lib.host_put(dialogs, canon_names.NAMES["DIALOG_COUNT"].number)
        self.lib.host_put(dialogs + 4 * 66, model - dialogs)
        for at, value in {0: 1, 4: 1, 28: 52, 32: 720 << 16, 36: 480}.items():
            self.lib.host_put(model + at, value)
        for drive, width in ((0, 3840), (2, 4096)):
            row = ROWS + 0x100 * drive
            self.put(**{f"MOVIE_ROWS+{4 * drive}": row})
            for at, value in {0x64: width - 1, 0x68: 2303, 0xB0: ROWS + 0x2000, 0xBC: 1, 0xC0: 1, 0xC4: 1, 0xC8: 1}.items():
                self.lib.host_put(row + at, value)
        self.lib.host_put(ROWS + 0x2000, 0x10000)
        self.block(0x278, 128), self.block(0x288, 128 << 16), self.block(0xFC, 40 << 16 | 40)
        self.lens(**lens)
        self.put(**words)
        if self.log:
            self._open, self._write = OPEN(self.open), WRITE(self.write)
            self.lib.host_card(C.cast(self._open, C.c_void_p), C.cast(self._write, C.c_void_p))

    # memory
    def put(self, **words):
        for name, value in words.items():
            name, _, more = name.partition("+")
            self.lib.host_put(canon_names.NAMES[name].number + int(more or 0), value)

    def block(self, at, value):
        self.lib.host_put(BLOCK + at, value & 0xFFFFFFFF)

    def number(self, name):
        return C.c_uint32.in_dll(self.lib, "host_" + name)

    def stack(self, name=b"EIS\0", size=1024, free=STACK_FREE, never=STACK_NEVER):
        self.put(KERNEL_CURRENT_TASK=TASK)
        for at, value in {TASK + 0x1C: STACK, TASK + 0x20: size, TASK + 0x24: 0xE0F00001}.items():
            self.lib.host_put(at, value)
        text = b"-" + name + b"---"
        for at in (0, 4):
            self.lib.host_put(0xE0F00000 + at, int.from_bytes(text[at:at + 4], "little"))
        for at in range(0, size, 4):
            self.lib.host_put(STACK + at, 0x19980218 if at < never else 1)
        C.c_uint32.in_dll(self.lib, "ce_host_stack").value = STACK + free

    def clip_word(self, name):
        """One of the first words of struct ce_clip."""
        names = ("state", "count", "lost", "begun", "number", "missed", "stops", "busy")
        return (C.c_uint32 * len(names)).in_dll(self.lib, "ce_clip"), names.index(name)

    def lens(self, focal=35, name=b"", model=0, stabilizer=True, mount=3, special=0):
        data = canon_names.NAMES["LENS_DATA"].number
        text = bytes(0x5A - 0x58 - 1) + bytes([len(name)]) + name + bytes(48 - len(name))
        for at in range(0, len(text) - 3, 4):
            self.lib.host_put(data + 0x58 + at, int.from_bytes(text[at:at + 4], "little"))
        self.lib.host_put(data, 1 | (1 << 20 if stabilizer else 0))
        self.lib.host_put(data + 0x54, mount << 24)
        self.lib.host_put(data + 0xF0, special)
        self.put(LENS_THERE=0x100, LENS_NUMBERS=model << 16, LENS_FOCAL=focal, LENS_SHARES=int(stabilizer), LENS_READY=1, LENS_SWITCH=1,
                 LENS_TARGET=1, **{"LENS_NUMBERS+4": 7, "LENS_LIVE+64": focal})

    # card
    def open(self, path, mode):
        name = path.decode()
        self.opened.append((name, mode))
        if self.fails:
            self.number("error").value = self.fails.pop(0)
            return -1
        if name in self.files:
            self.number("error").value = 0x8011
            return -1
        self.files[name] = b""
        self.handles[len(self.files) + 2] = name
        return len(self.files) + 2

    def write(self, file, data, count):
        self.files[self.handles[file]] += data[:count]
        return count

    def number_of_the_last_log(self):
        return len(self.files)

    # time
    def line(self):
        return C.c_char_p(C.addressof(C.c_char.in_dll(self.lib, "host_text"))).value.decode()

    def tick(self):
        waits = self.log and self.number("at").value == UNMAP
        self.lib.calm_edges_step()
        if waits and not self.number("at").value:
            self.wait(self.number("held").value / 1e6)
        if self.gui:
            self.lib.host_gui(0)
        if self.line() and (not self.shown or self.shown[-1] != self.line()):
            self.shown.append(self.line())

    def movie_modes(self):
        """Canon's rows of normal 4K (7 to 9), 4K HQ (13 to 15) and fast 4K (19 to 21), 17:9. 29 to 31: an invented mode with the picture of normal 4K."""
        zoom, whole = ROWS + 0x3000, ROWS + 0x3010
        self.lib.host_put(zoom, 0xB333), self.lib.host_put(whole, 0xFFDE)
        small, large = (4096, 2160, zoom, 1, 1, 2, 2), (5848, 3084, whole, 731, 257, 1024, 360)
        for drive, row in ((7, small), (9, small), (13, small), (15, large), (19, small), (21, (5120, 2700, whole, 5, 5, 8, 8)), (29, small), (31, small)):
            at = ROWS + 0x100 * drive
            self.put(**{f"MOVIE_ROWS+{4 * drive}": at})
            for place, value in zip((0x64, 0x68, 0xB0, 0xBC, 0xC0, 0xC4, 0xC8), (row[0] - 1, row[1] - 1, *row[2:])):
                self.lib.host_put(at + place, value)

    def picture(self, side=0.0, up=0.0, canon=(0, 0), more=0, on=1, one=0x100, step=1):
        """side, up: turn of the camera in degree/s, a hand always trembles a little too. canon: Canon's own words."""
        self.frame += step
        side, up = side + 0.4 * math.sin(self.frame * 0.7), up + 0.3 * math.cos(self.frame * 0.9)
        self.side = self.side * 0.98 + side * self.period / 1e6 * 1143.8  # Canon's angle, which leaks away
        self.up = self.up * 0.98 + up * self.period / 1e6 * 1143.8
        self.block(0xE4, int(side * 1600)), self.block(0xE8, int(up * 1600))
        x, y = canon
        matrix = (C.c_int32 * 12)(*self.matrix(x, y, on, one))
        before = tuple(matrix)
        self.lib.host_picture(self.frame, int(self.up), int(self.side), 4000 + more, matrix)
        self.pictures.append((before, tuple(matrix)))
        return tuple(matrix)

    @staticmethod
    def matrix(x, y, on, one):
        """Canon's 12 words of a picture that is neither moved nor turned; x, y in counts."""
        return on, 0, 0, 1 << 25, 0, 0, 0, 1 << 25, 0, x * 256, y * 256, one

    def wait(self, seconds):
        """Nobody gets to do anything for so long."""
        self.time += int(seconds * 1e6)
        self.next = max(self.next, self.time)

    def follow(self, turns):
        """The turns of a recording, one pair for each picture."""
        clock = self.number("clock")
        for side, up in turns:
            while self.next >= self.time + TICK:
                self.time += TICK
                clock.value = self.time
                self.tick()
            clock.value = self.next
            self.picture(side=side, up=up)
            self.next += self.period

    def run(self, seconds, **turn):
        """So much time goes by, with pictures and ticks as they come in a camera."""
        clock, end = self.number("clock"), self.time + int(seconds * 1e6)
        while self.time < end:
            while self.next < self.time + TICK:
                clock.value = self.next
                self.picture(**turn)
                self.next += self.period
            self.time += TICK
            clock.value = self.time
            self.tick()
