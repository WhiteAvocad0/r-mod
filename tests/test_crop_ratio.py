"""--crop-ratio camera: one height for every step of a photo, changed only while Canon has no photo in work."""
import ctypes
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
XPAN = ROOT / "src" / "experimental" / "xpan"
TOOLS = XPAN / "tools"
sys.path[:0] = [str(ROOT / "tools"), str(TOOLS), str(ROOT / "tests")]

import build
import crop_ratio as cr
import feature_contract
import frame_row_profile
from host_cc import find_host_cc
import test_xpan_jpeg_review as jpeg_review
import test_xpan_review_fix as review

U32 = ctypes.c_uint32
HEIGHTS = range(cr.MIN_HEIGHT, cr.MAX_HEIGHT + 1, cr.STEP)
INFO = 0x1000000E
DIALOG, ITEM, FADE, LABEL = 0x359C0, 0x359C4, 0x359E0, 0x3C260
OWNER_SLOT, OWNER = 0x171DC, 0x00200000
BUSY = (0xA0D4, 0xA0D8, 0x16DD4, 0x17454)
HOST = """
#include <stdint.h>
static struct { uint32_t a, v; } m[64]; static uint32_t n; uint32_t refreshes, refresh_argument, label_at_refresh;
uint32_t crop_ratio_host_read(uint32_t a) { for (uint32_t i = 0; i < n; ++i) if (m[i].a == a) return m[i].v; return 0; }
void crop_ratio_host_write(uint32_t a, uint32_t v) {
    for (uint32_t i = 0; i < n; ++i) if (m[i].a == a) { m[i].v = v; return; }
    m[n].a = a; m[n++].v = v; }
uint32_t menu_focus, menu_opens, menu_type, menu_open_result, menu_shown;
uint32_t crop_menu_host_focus(void) { return menu_focus; }
uint32_t crop_menu_host_open(uint32_t type) { ++menu_opens; menu_type = type; return menu_open_result; }
void crop_menu_host_show(uint32_t row) { menu_shown = row; }
void crop_ratio_host_refresh(uint32_t v) { ++refreshes; refresh_argument = v; label_at_refresh = crop_ratio_host_read(0x3C260); }
"""


class Geometry(ctypes.Structure):
    _fields_ = [("height", U32), ("jpeg", U32 * 20), ("roi_a", U32 * 12), ("roi_b", U32 * 12), ("preview", U32 * 10),
                ("label", ctypes.c_char * 16), ("rows", U32 * 12 * 12)]


class Facts(ctypes.Structure):
    _fields_ = [("words", U32 * 5), ("current_width", U32), ("current_height", U32)]


class CropRatioTests(unittest.TestCase):
    sources = ()

    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.dir, cls.n = Path(tmp.name), 0
        (cls.dir / "frame-row").mkdir()
        (cls.dir / "frame-row" / "frame_row_constants.h").write_text(
            frame_row_profile.render_synthetic_constants_header())
        (cls.dir / "host.c").write_text(HOST)

    def setUp(self):  # a fresh library: the state after power-on
        type(self).n += 1
        path = self.dir / f"ratio{self.n}.so"
        subprocess.run([find_host_cc(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC", "-DR5_CROP_RATIO=1",
                        "-DCROP_RATIO_HOST", "-DXPAN_RECT_HOST", "-DXPAN_GUI_HOST", "-DXPAN_JPEG_HOST",
                        "-I", str(self.dir), "-I", str(XPAN), str(self.dir / "host.c"),
                        *(str(XPAN / n) for n in (*self.sources, "crop_ratio.c", "crop_menu.c", "frame_memory.c", "rect_crop.c", "gui_crop.c",
                                                  "preview_fix.c", "playback_box.c", "jpeg_crop.c")),
                        "-o", str(path)], check=True, capture_output=True, text=True)
        self.lib = ctypes.CDLL(str(path))
        self.lib.crop_ratio_active.restype = ctypes.POINTER(Geometry)
        self.lib.crop_ratio_row.restype = self.lib.xpan_jpeg_crop_parameters.restype = ctypes.POINTER(U32)
        self.lib.xpan_roi_crop_record.restype = self.lib.xpan_preview_record.restype = ctypes.POINTER(U32)
        for address, value in ((OWNER_SLOT, OWNER), (OWNER + 0x18C0, 0x55000007), (OWNER + 0x22B4, 8192),
                               (OWNER + 0x22B8, 3024), (DIALOG, 0x44000), (ITEM, 52), (LABEL, 271)):
            self.write(address, value)

    def write(self, address, value):
        self.lib.crop_ratio_host_write(U32(address), U32(value))

    def read(self, address):
        return self.lib.crop_ratio_host_read(U32(address)) & 0xFFFFFFFF

    def set(self, height):
        return self.lib.crop_ratio_set(U32(height))

    @property
    def now(self):
        return self.lib.crop_ratio_active().contents

    def box(self, *words):
        facts = Facts((U32 * 5)(*words), 8192, 5464)
        ratio = (U32 * 2)()
        kind = self.lib.playback_box_kind(ctypes.byref(facts))
        return kind, tuple(ratio) if self.lib.playback_box_ratio(ctypes.byref(facts), ratio) else None

    def test_the_start_is_the_fixed_xpan(self):
        g = self.now
        self.assertEqual((g.height, g.label), (3024, b"XPan 2.71:1"))
        self.assertEqual(tuple(g.jpeg), (8192, 8192, 3024, 0, 0, 512, 512, 512, 15, 8, 8, 8, 377, 1920, 15, 16, 1, 1, 4, 4))
        self.assertEqual(tuple(g.roi_a), (8192, 1, 1, 1, 1, 0, 0, 1, 0, 1220, 8192, 3024))
        self.assertEqual(tuple(g.preview), (240, 240, 240, 7, 8, 8, 8, 87, 1920, 704))
        self.assertEqual(self.lib.crop_ratio_shot_height(), 3024)
        header = (self.dir / "frame-row" / "frame_row_constants.h").read_text()
        projected = [tuple(int(v[:-1]) for v in m.split(",")) for m in re.findall(r"\},\{([0-9u,]+)\}\}", header)]
        self.assertEqual([tuple(self.lib.crop_ratio_row(i)[:12]) for i in range(12)], projected)

    def test_every_height_gives_one_consistent_set(self):
        for h in HEIGHTS:
            with self.subTest(height=h):
                self.assertEqual(self.set(h), 1)
                g, top = self.now, (5464 - h) // 2
                self.assertEqual(tuple(self.lib.xpan_jpeg_crop_parameters()[:13])[2::10], (h, h // 8 - 1))
                for va, roi in ((0xE1D5C088, g.roi_a), (0xE1D5C358, g.roi_b)):
                    self.assertEqual(tuple(self.lib.xpan_roi_crop_record(U32(va))[:12])[9:], (top, 8192, h))
                    self.assertEqual(tuple(roi)[9:], (top, 8192, h))
                self.assertEqual(top % 8, 4)
                rows = h * 15 // 64
                self.assertEqual((g.preview[7], g.preview[9]), (rows // 8 - 1, rows & ~7))
                self.assertEqual(h // 8 % 2, 0)  # the review band is centred in 682 rows
                self.assertLessEqual(abs(float(g.label.split()[1][:-2]) - 8192 / h), 0.00501)
                self.assertEqual(self.read(OWNER + 0x22B8), h)
                rect = (U32 * 12)(8192, 4608, 8192, 4608, 5, 6, 8192, 4608, 8192, 5464)
                self.assertEqual(self.lib.xpan_rect_project(1, 0, 7, rect), 1)
                self.assertEqual(tuple(rect), (8192, h, 8192, h, 5, 6, 8192, h, 8192, 5464, 0, 0))
                self.assertEqual(self.box(7, 8192, h, 0, top), (1, (8192, h)))
                self.assertEqual(self.box(7, 8192, h, 0, 0), (2, (8192, h)))
                self.assertEqual(self.box(7, 8192, h, 0, top + 8)[0], 0)

    def test_the_live_view_rows_are_centred_and_even(self):
        stock = [r["original"] for r in self.synthetic()]
        for h in (2048, 2736, 3424, 4096, 4592):
            self.set(h)
            for i, o in enumerate(stock):
                row = self.lib.crop_ratio_row(i)[:12]
                self.assertEqual(row[7] % 2, 0)
                self.assertLessEqual(abs(row[7] - o[7] * h / 4608), 1)
                self.assertEqual((row[9] - o[9], row[11] - o[11]), ((o[7] - row[7]) // 2,) * 2)
                self.assertEqual([v for k, v in enumerate(row) if k not in (7, 9, 11)],
                                 [v for k, v in enumerate(o) if k not in (7, 9, 11)])

    def synthetic(self):
        header = (self.dir / "frame-row" / "frame_row_constants.h").read_text()
        return [{"original": [int(v[:-1]) for v in m.split(",")]} for m in re.findall(r"\{\{([0-9u,]+)\},", header)]

    def test_photos_that_are_not_ours_stay_stock(self):
        for words in ((7, 8192, 4608, 0, 428), (7, 8192, 4608, 0, 0), (0, 8192, 5464, 0, 0), (7, 8192, 3024, 8, 1220),
                      (7, 6000, 3024, 0, 1220), (6, 8192, 3024, 0, 1220), (7, 8192, 3032, 0, 1216), (7, 8192, 2032, 0, 1716)):
            self.assertEqual(self.box(*words), (0, None), words)

    def test_a_photo_in_work_keeps_its_ratio(self):
        for word in BUSY:
            self.write(word, 4)
            self.assertEqual(self.set(4096), 0)
            self.lib.crop_ratio_key(U32(INFO))
            self.assertEqual((self.now.height, self.read(OWNER + 0x22B8), self.read(LABEL)), (3024, 3024, 271))
            self.write(word, 0)
        self.assertEqual(U32.in_dll(self.lib, "refreshes").value, 0)

    def test_the_review_keeps_the_ratio_of_the_photo(self):
        self.set(4096)
        self.lib.crop_ratio_mark_shot()
        self.set(2048)
        self.assertEqual((self.now.height, self.lib.crop_ratio_shot_height()), (2048, 4096))

    def test_other_heights_are_refused(self):
        for h in (0, 2032, 2056, 3025, 4608, 5464, 0xFFFFFFFF):
            self.assertEqual(self.set(h), 0)
        self.assertEqual(self.now.height, 3024)

    def test_a_record_handed_out_survives_the_next_change(self):
        for first, second in ((2048, 4096), (4096, 3424), (3424, 2736)):
            self.set(first)
            held = self.lib.xpan_jpeg_crop_parameters()
            self.set(second)
            self.assertEqual((held[2], self.now.height), (first, second))

    def test_info_steps_through_the_ratios_and_redraws_the_label(self):
        seen = []
        for _ in range(6):
            self.write(LABEL, 271)
            self.lib.crop_ratio_key(U32(INFO))
            seen.append(self.now.height)
            self.assertEqual([U32.in_dll(self.lib, n).value for n in ("refresh_argument", "label_at_refresh")], [1, 0])
        self.assertEqual(seen, [*cr.STOPS[1:], cr.STOPS[0], cr.STOPS[1]])

    def test_the_key_works_only_on_the_aspect_item_with_xpan(self):
        for address, value in ((DIALOG, 0), (ITEM, 50), (FADE, 1), (OWNER + 0x18C0, 0x07000000), (OWNER_SLOT, 0)):
            old = self.read(address)
            self.write(address, value)
            self.lib.crop_ratio_key(U32(INFO))
            self.write(address, old)
        for event in (0x10000014, 0x81C, 0x81D, 0x83C, 0x841, 0):
            self.lib.crop_ratio_key(U32(event))
        self.assertEqual((self.now.height, U32.in_dll(self.lib, "refreshes").value), (3024, 0))

    def test_another_label_is_not_touched(self):
        self.write(LABEL, 99)
        self.lib.crop_ratio_key(U32(INFO))
        self.assertEqual((self.now.height, self.read(LABEL)), (cr.STOPS[1], 99))


class CropMenuTests(CropRatioTests):
    """A ratio typed in the menu. The inherited tests run again with the menu code linked."""

    TRASH, TOP, KEYBOARD = 0x10000014, 0x800, 17
    SP = 0x00100000

    def setUp(self):
        super().setUp()
        self.lib.crop_menu_text.restype = ctypes.c_char_p
        self.write(0x37250, 0x1234)
        self.var("menu_focus").value = 25

    def var(self, name):
        return U32.in_dll(self.lib, name)

    def event(self, event):
        return self.lib.crop_menu_event(U32(event))

    def type(self, text, kind=KEYBOARD):
        used = self.event(self.TRASH)
        if text is not None:
            self.lib.crop_menu_store(U32(kind), text.encode())
        self.var("menu_shown").value = 0
        self.assertEqual(self.event(self.TOP), 0)  # Canon draws the page itself
        return used

    def line(self, changed=None):
        """What Canon's string getter returns for the page's text line; changed: one stack word of another caller."""
        for offset, value in {0x24: 0xE0BC5E99, 8: 0x010C0900, 0xC: 271, 0x10: 9, **(changed or {})}.items():
            self.write(self.SP + offset, value)
        return self.lib.crop_menu_text(U32(self.SP))

    def test_parse(self):
        for text, height in (("65:24", 3024), ("21:9", 3504), ("2.39:1", 3424), ("2.39", 3424), ("4:1", 2048), ("2/1", 4096),
                             ("1.85-1", 4432), ("235x100", 3488), (" 2 : 1 ", 4096), ("2.3333333", 3504), ("9999:5600", 4592),
                             ("16:9", 0), ("3:2", 0), ("4.1:1", 0), ("1:2", 0), ("", 0), (":", 0), ("65:", 0), (":24", 0),
                             ("abc", 0), ("65:24:1", 0), ("12345:1", 0), ("0:0", 0), ("1:0", 0), ("-2:1", 0), ("2..1", 0)):
            self.assertEqual(self.lib.crop_menu_parse(text.encode()), height, text)

    def test_every_pair_gives_the_nearest_height_or_is_refused(self):
        for x in range(1, 100):
            for y in range(1, 60):
                nearest = (2 * 512 * y + x) // (2 * x) * 16
                self.assertEqual(self.lib.crop_menu_parse(f"{x}:{y}".encode()), nearest if nearest in HEIGHTS else 0, (x, y))

    def test_a_typed_ratio_is_used_and_shown(self):
        self.assertEqual(self.type("21:9"), 1)
        self.assertEqual((self.var("menu_opens").value, self.var("menu_type").value, self.var("menu_shown").value), (1, 17, 25))
        self.assertEqual((self.now.height, self.line()), (3504, b"Crop 2.34:1 (trash: edit)"))

    def test_a_refused_text_says_why_once(self):
        self.type("16:9")
        self.assertEqual((self.now.height, self.line(), self.line()), (3024, b"Use 1.79:1 to 4:1", b"XPan 2.71:1 (trash: edit)"))
        self.event(self.TRASH)
        self.lib.crop_menu_store(U32(17), b"2:1")
        self.write(0xA0D4, 4)
        self.event(self.TOP)
        self.assertEqual((self.now.height, self.line()), (3024, b"Busy, try again"))

    def test_cancel_and_empty_text_change_nothing(self):
        for text in (None, ""):
            self.type(text)
            self.assertEqual((self.now.height, self.line()), (3024, b"XPan 2.71:1 (trash: edit)"))

    def test_only_our_own_keyboard_is_read(self):
        self.lib.crop_menu_store(U32(17), b"2:1")  # not opened by the mod
        self.event(self.TOP)
        self.type("2:1", kind=8)
        self.var("menu_open_result").value = 1  # Canon refused to open it
        self.type("2:1")
        self.assertEqual(self.now.height, 3024)

    def test_a_long_text_is_cut_at_the_keyboard_s_own_limit(self):
        self.type("2:1" + " " * 17 + "9")
        self.assertEqual(self.now.height, 4096)

    def test_the_trash_button_is_used_only_on_the_xpan_row(self):
        for row in (13, 16, 19, 22, 0):
            self.var("menu_focus").value = row
            self.assertEqual(self.event(self.TRASH), 0)
        self.var("menu_focus").value = 25
        self.write(0x37254, 1)  # the page swallows keys
        self.assertEqual(self.event(self.TRASH), 0)
        self.write(0x37254, 0)
        self.write(0x37250, 0)  # no page
        self.assertEqual(self.event(self.TRASH), 0)
        self.assertEqual(self.var("menu_opens").value, 0)

    def test_only_that_text_line_gets_the_text(self):
        for offset, value in ((0x24, 0xE061E9B3), (8, 0xB), (0xC, 272), (0x10, 8)):
            self.assertIsNone(self.line({offset: value}))

    def test_the_typed_ratio_joins_the_info_steps(self):
        def steps(n):
            seen = []
            for _ in range(n):
                self.lib.crop_ratio_key(U32(INFO))
                seen.append(self.now.height)
            return seen
        self.type("21:9")
        self.assertEqual(steps(7), [*cr.STOPS, 3504, cr.STOPS[0]])
        self.type("2.39")  # one of the stops: no extra step
        self.assertEqual(steps(5), [*cr.STOPS])


STORE_HOST = """
#include <string.h>
#include "crop_store.h"
uint32_t s_idle = 1, s_have, s_len, s_busy_io, s_creates, s_removes, s_flushes, s_fail_create, s_fail_map, s_fail_write, s_fail_open, s_open_fds;
uint8_t s_card[512]; extern const uint32_t *const crop_store_host_file;
static void io(void) { if (!s_idle) ++s_busy_io; }
static int name(const char *p) { return !strcmp(p, "B:/RMOD.CFG"); }
static uint32_t f_idle(void) { return s_idle; }
static int32_t f_open(const char *p, uint32_t m) { (void)m; io(); if (!name(p) || !s_have || s_fail_open) return -1; ++s_open_fds; return 3; }
static void *f_uncached(void *b, uint32_t n) { (void)n; return b; }
static int32_t f_read(int32_t fd, void *b, uint32_t n) { (void)fd; io(); uint32_t k = s_len < n ? s_len : n; memcpy(b, s_card, k); return (int32_t)k; }
static int32_t f_close(int32_t fd) { (void)fd; io(); --s_open_fds; return 0; }
static int32_t f_remove(const char *p) { io(); if (name(p)) { ++s_removes; s_have = 0; } return 0; }
static int32_t f_create(const char *p) { io(); if (!name(p) || s_fail_create) return -1; ++s_creates; ++s_open_fds; s_have = 1; s_len = 0; return 5; }
static int32_t f_map(uint32_t o[2], uint32_t va, uint32_t n, uint32_t a, uint32_t b) { (void)a; (void)b; if ((va | n) & 31u) return -1; o[0] = va; o[1] = 0; return s_fail_map ? -1 : 0; }
static int32_t f_unmap(uint32_t va, uint32_t n, uint32_t a, uint32_t b) { (void)va; (void)n; (void)a; (void)b; return 0; }
static int32_t f_write(int32_t fd, uint32_t u, uint32_t lo, uint32_t hi, uint32_t n) { (void)fd; (void)u; (void)lo; (void)hi; io(); if (s_fail_write) return -1; s_len = n; memcpy(s_card, crop_store_host_file, n); return (int32_t)n; }
static int32_t f_flush(const char *d) { io(); ++s_flushes; return strcmp(d, "B:/"); }
const struct crop_store_api crop_store_api = {f_idle, f_open, f_uncached, f_read, f_close, f_remove, f_create, f_map, f_write, f_unmap, f_flush};
"""


class CropStoreTests(CropRatioTests):
    """The ratio after power-off. setUp loads a fresh library: a start of the camera; restart() starts it again."""

    def setUp(self):
        (self.dir / "host.c").write_text(HOST + STORE_HOST)
        self.sources = ("crop_store.c",)
        super().setUp()

    def restart(self, change=None):
        """Power off and on with the same card."""
        card = bytes((ctypes.c_uint8 * 512).in_dll(self.lib, "s_card")), self.var("s_have").value, self.var("s_len").value
        super().setUp()
        data = bytearray(card[0])
        if change:
            change(data)
        ctypes.memmove(ctypes.addressof((ctypes.c_uint8 * 512).in_dll(self.lib, "s_card")), bytes(data), 512)
        self.var("s_have").value, self.var("s_len").value = card[1:]

    def var(self, name):
        return U32.in_dll(self.lib, name)

    def run_ticks(self, n):
        for _ in range(n):
            self.lib.crop_store_step()
        self.assertEqual((self.var("s_busy_io").value, self.var("s_open_fds").value), (0, 0))

    def use(self, height, typed=0):
        self.assertEqual(self.set(height), 1)
        if typed:
            self.lib.crop_ratio_keep(U32(typed))

    def test_every_height_comes_back(self):
        for h in (2048, 2736, 3504, 4592, 3024):
            self.run_ticks(260)
            self.use(h, h)
            self.run_ticks(110)
            self.restart()
            self.run_ticks(249)
            self.assertEqual(self.now.height, 3024)
            self.run_ticks(1)
            self.assertEqual((self.now.height, self.lib.crop_ratio_kept()), (h, 3504 if h == 3504 else 4592 if h == 4592 else 0))

    def test_the_typed_ratio_stays_in_the_info_steps(self):
        self.run_ticks(260)
        self.use(3504, 3504)
        self.use(2048)
        self.run_ticks(110)
        self.restart()
        self.run_ticks(260)
        self.assertEqual((self.now.height, self.lib.crop_ratio_kept()), (2048, 3504))

    def test_nothing_is_written_without_a_change(self):
        self.run_ticks(2000)
        self.assertEqual([self.var(n).value for n in ("s_creates", "s_removes", "s_flushes")], [0, 0, 0])
        self.use(4096)
        self.run_ticks(99)
        self.use(2048)  # still stepping through
        self.run_ticks(100)
        self.assertEqual(self.var("s_creates").value, 0)
        self.run_ticks(2000)
        self.assertEqual([self.var(n).value for n in ("s_creates", "s_removes", "s_flushes")], [1, 1, 1])
        self.restart()
        self.run_ticks(2000)
        self.assertEqual((self.now.height, self.var("s_creates").value), (2048, 0))

    def test_back_to_the_stored_ratio_writes_nothing(self):
        self.run_ticks(260)
        self.use(4096)
        self.run_ticks(50)
        self.use(3024)
        self.run_ticks(500)
        self.assertEqual(self.var("s_creates").value, 0)

    def test_a_busy_camera_waits(self):
        self.run_ticks(260)
        self.use(4096)
        self.var("s_idle").value = 0
        self.run_ticks(1000)
        self.assertEqual(self.var("s_creates").value, 0)
        self.var("s_idle").value = 1
        self.run_ticks(1)
        self.assertEqual(self.var("s_creates").value, 1)

    def test_a_photo_at_the_load_does_not_lose_the_setting(self):
        self.run_ticks(260)
        self.use(4096)
        self.run_ticks(110)
        self.restart()
        self.write(0xA0D4, 4)  # busy for the change, after the file was read
        self.run_ticks(800)
        self.assertEqual((self.now.height, self.var("s_creates").value), (3024, 0))
        self.write(0xA0D4, 0)
        self.run_ticks(1)
        self.assertEqual(self.now.height, 4096)

    def test_the_user_wins_over_the_file(self):
        self.run_ticks(260)
        self.use(4096)
        self.run_ticks(110)
        self.restart()
        self.run_ticks(100)
        self.use(2048)
        self.run_ticks(400)
        self.assertEqual((self.now.height, self.var("s_creates").value), (2048, 1))

    def test_a_choice_before_the_load_keeps_the_typed_ratio(self):
        """Seen on the camera, 17 December 2026: INFO right after the start, and the typed ratio was gone."""
        self.run_ticks(260)
        self.use(3504, 3504)
        self.run_ticks(110)
        self.restart()
        self.run_ticks(100)
        self.use(4096)  # INFO, before the file is read
        self.run_ticks(400)
        self.assertEqual((self.now.height, self.lib.crop_ratio_kept()), (4096, 3504))
        self.restart()
        self.run_ticks(260)
        self.assertEqual((self.now.height, self.lib.crop_ratio_kept()), (4096, 3504))

    def test_a_ratio_typed_before_the_load_wins(self):
        for typed, kept in ((3600, 3600), (2048, 0)):  # 2048 is one of the stops
            self.setUp()
            self.run_ticks(260)
            self.use(3504, 3504)
            self.run_ticks(110)
            self.restart()
            self.run_ticks(100)
            self.use(typed, typed)
            self.run_ticks(400)
            self.assertEqual((self.now.height, self.lib.crop_ratio_kept()), (typed, kept))

    def test_a_damaged_file_is_ignored(self):
        def flip(at):
            return lambda d: d.__setitem__(at, d[at] ^ 1)

        def resum(d, height):  # a right sum around a wrong value
            words = [int.from_bytes(d[i:i + 4], "little") for i in range(0, 512, 4)]
            words[2], words[3] = height, height ^ 0xFFFFFFFF
            s = 0x52353231
            for w in words[:-1]:
                s = ((s << 5 | s >> 27) ^ w) & 0xFFFFFFFF
            d[:] = b"".join(w.to_bytes(4, "little") for w in (*words[:-1], s))
        self.run_ticks(260)
        self.use(4096)
        self.run_ticks(110)
        for change in (*map(flip, (0, 4, 8, 9, 12, 100, 508)), lambda d: resum(d, 4608), lambda d: resum(d, 3025),
                       lambda d: resum(d, 4096 | 100 << 16), lambda d: resum(d, 0)):
            self.restart(change)
            self.run_ticks(400)
            self.assertEqual((self.now.height, self.var("s_creates").value), (3024, 0))
            change_back = self.var("s_have").value  # the file stays as it is
            self.assertEqual(change_back, 1)
            self.setUp()
            self.run_ticks(260)
            self.use(4096)
            self.run_ticks(110)
        self.restart(lambda d: resum(d, 2048))  # the helper itself makes valid files
        self.run_ticks(400)
        self.assertEqual(self.now.height, 2048)

    def test_card_errors(self):
        for fault in ("s_fail_create", "s_fail_map", "s_fail_write"):
            self.setUp()
            self.run_ticks(260)
            self.use(4096)
            self.var(fault).value = 1
            self.run_ticks(3000)
            self.assertLessEqual(self.var("s_removes").value, 1)  # not over and over
            self.assertEqual(self.now.height, 4096)
            self.var(fault).value = 0
            self.use(2048)
            self.run_ticks(110)
            self.restart()
            self.run_ticks(260)
            self.assertEqual(self.now.height, 2048)
        self.restart()
        self.var("s_fail_open").value = 1
        self.run_ticks(1000)
        self.assertEqual((self.now.height, self.var("s_creates").value), (3024, 0))


def review_lib(test):
    """The review code as --crop-ratio builds it."""
    tmp = tempfile.TemporaryDirectory()
    test.addClassCleanup(tmp.cleanup)
    (Path(tmp.name) / "frame-row").mkdir()
    (Path(tmp.name) / "frame-row" / "frame_row_constants.h").write_text(
        frame_row_profile.render_synthetic_constants_header())
    (Path(tmp.name) / "host.c").write_text(HOST)
    return review.build_lib("-DR5_CROP_RATIO=1", "-DCROP_RATIO_HOST", "-I", tmp.name, str(Path(tmp.name) / "host.c"),
                            str(XPAN / "crop_ratio.c"), str(XPAN / "crop_menu.c"))


class ReviewWithTheOption(review.ReviewFixTests):
    """Every review test again, and the band of a photo taken at another ratio."""

    @classmethod
    def setUpClass(cls):
        cls.base = review_lib(cls)

    def test_the_band_is_the_photo_s_own(self):
        cam = self.cam
        for height, flags in ((2048, 0x100101), (2736, 0x1), (4096, 0x100101), (4592, 0x100000)):
            self.assertEqual(cam.lib.crop_ratio_set(U32(height)), 1)
            cam.shot(flags=flags)
            cam.lib.crop_ratio_set(U32(3424))  # changed after the photo: its review keeps the old band
            cam.outline()
            rows = height // 8
            self.assertEqual(cam.crop()[1:], (0, [0, (682 - rows) // 2, 0, (682 - rows) // 2, 1024, rows]))
            cam.end_review()


class JpegReviewWithTheOption(jpeg_review.LetterboxAndToken):
    @classmethod
    def setUpClass(cls):
        cls.base = review_lib(cls)
        jpeg_review.LetterboxAndToken.n = 0  # its setUp counts on the base class


class CropRatioBuildTests(unittest.TestCase):
    def test_the_option_belongs_to_the_crop(self):
        option = build.FEATURES.options["crop_ratio"]
        self.assertEqual((option.profiles, option.values, option.default), (("xpan-crop",), cr.CHOICES, cr.OFF))
        with self.assertRaisesRegex(ValueError, "--crop-ratio"):
            cr.admit_choice("free")
        error = build.api_selection_error("extras", startup_wav=None, shutter_wav=None,
                                          options={"screenshot": "rate", "crop_ratio": "camera"})
        self.assertEqual(error, "--crop-ratio requires --profile xpan-crop")

    def test_the_hook_is_linked_only_when_selected(self):
        _, stock, _ = feature_contract.load_hooks()
        _, chosen, _ = feature_contract.load_hooks(optional_extensions=(cr.HOOK_EXTENSION,))
        cr.check_hooks(stock, selected=False)
        cr.check_hooks(chosen, selected=True)
        self.assertEqual(len(chosen) - len(stock), 3)
        for hooks, selected in ((stock, True), (chosen, False)):
            with self.assertRaises(ValueError):
                cr.check_hooks(hooks, selected=selected)

    def test_the_lists_match_the_source(self):
        source, header = ((XPAN / n).read_text() for n in ("crop_ratio.c", "crop_ratio.h"))
        stops = re.search(r"crop_ratio_stops\[CROP_RATIO_STOPS\] DATA = \{(.*?)\}", source).group(1)
        self.assertEqual(tuple(3024 if "XPAN" in s else int(s.strip(" u")) for s in stops.split(",")), cr.STOPS)
        for name, value in (("MIN_HEIGHT", cr.MIN_HEIGHT), ("MAX_HEIGHT", cr.MAX_HEIGHT), ("STEP", cr.STEP)):
            self.assertIn(f"#define CROP_RATIO_{name} {value}u", header)
        pages = {e["address"] for e in json.loads((ROOT / "config" / "xpan_target_contract.json").read_text())[
            "crop_ratio_code_fingerprints"]}
        guards = {int(p, 16) for p in json.loads((TOOLS / cr.HOOK_EXTENSION).read_text())["source_guard_pages"]}
        self.assertEqual(pages, guards | {h[0] & ~4095 for h in cr.HOOKS})


if __name__ == "__main__":
    unittest.main()
