"""Issue #34: the preview and thumbnail inside an XPan JPEG use only the rows the crop filled, in both photo modes."""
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
sys.path[:0] = [str(ROOT / "tools"), str(TOOLS)]

import feature_contract
from host_cc import find_host_cc

# Requests and records of Canon's own code, run from the ROM in an emulator on 16 December 2026.
PHOTO, SMALL = (0x16800000, 3), (0x1C840000, 5)
PREVIEW = (0x078A0000, 2)
THUMB = (*PREVIEW, 0, 0, 0x07C95000, 2, 0, 0, 1920, 0, 160, 0, 0, 0, 15, 0, 0, 1920, 0, 0, 0, 1080, 0, 8, 8, 2, 3, 2, 3, 0)
RECORD = (240, 240, 240, 7, 8, 8, 8, 134, 1920, 1080)
XPAN_RECORD = (240, 240, 240, 7, 8, 8, 8, 87, 1920, 704)
U32 = ctypes.c_uint32


class PreviewTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.n = 0

    def setUp(self):  # a fresh library, so every test starts as the camera does after power-on
        type(self).n += 1
        path = Path(self.tmp.name) / f"preview{self.n}.so"
        subprocess.run([find_host_cc(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        str(XPAN / "preview_fix.c"), "-o", str(path)], check=True, capture_output=True, text=True)
        self.lib = ctypes.CDLL(str(path))
        self.lib.xpan_preview_record.restype = ctypes.POINTER(U32)

    def note(self, address, height=3024):
        self.lib.xpan_preview_note(U32(address[0]), U32(address[1]), U32(height))

    def height(self, address):
        return self.lib.xpan_preview_height(U32(address[0]), U32(address[1]))

    def resize(self, source, target, mode=0, tier=0, aspect=3):
        self.lib.xpan_preview_resize((U32 * 12)(mode, tier, aspect, 0, *source, 0, 0, *target, 0, 0))

    def thumb(self, words=THUMB):
        request = (U32 * 30)(*words)
        self.lib.xpan_preview_thumb(request)
        return tuple(request)

    def record(self, words=RECORD, address=PREVIEW):
        own = (U32 * 10)(*words)  # kept alive: the function may return this same record
        return tuple(self.lib.xpan_preview_record(own, (U32 * 2)(*address))[:10])

    def test_both_photo_modes_reach_both_readers(self):
        for source in (SMALL, PHOTO):  # RAW+JPEG scales the small copy, JPEG only the photo itself
            with self.subTest(source=source):
                self.setUp()
                self.note(source)
                self.resize(source, PREVIEW)
                want = list(THUMB)
                want[14], want[21] = 31, 696
                self.assertEqual(self.thumb(), tuple(want))
                self.assertEqual(self.record(), XPAN_RECORD)
                self.assertEqual(self.thumb(), tuple(want), "reading does not use the note up")

    def test_geometry(self):
        real = 3024 * 15 // 64
        self.assertEqual((self.lib.xpan_preview_rows(3024), real), (708, 708))
        self.assertLessEqual(704, real)
        for record in (RECORD, XPAN_RECORD):  # first + middle * (count - 1) + last, as E0CD8C50 adds them up
            first, middle, last, count, *rows, width, height = record
            self.assertEqual(first + middle * (count - 1) + last, width)
            self.assertEqual(rows[0] + rows[1] * (rows[3] - 1) + rows[2], height)
        self.assertEqual((696 % 24, 696 // 12, 31 + 696 // 12), (0, 58, 89))
        self.assertEqual((31 - 15, 105 - 89), (16, 16), "equal bars inside Canon's 16:9 area, rows 15..104")
        for height in (4608, 5464):
            self.assertEqual(self.lib.xpan_preview_rows(height), 0)

    def test_thumbnails_of_every_wider_ratio_stay_centred(self):
        for height in range(200, 4608, 8):
            self.note(PREVIEW, height)
            got, rows = self.thumb(), height * 15 // 64
            self.assertEqual(got[21] % 24, 0)
            self.assertLessEqual(got[21], rows)
            self.assertLess(rows - got[21], 24)
            self.assertEqual(got[14] + got[21] // 24, 15 + 45)  # the middle row never moves

    def test_stock_pictures_and_other_requests_are_left_alone(self):
        self.assertEqual((self.thumb(), self.record()), (THUMB, RECORD))
        self.note(SMALL)
        for change in ({"mode": 1}, {"tier": 1}, {"aspect": 0}, {"aspect": 1}, {"aspect": 2}):
            self.resize(SMALL, PREVIEW, **change)
            self.assertEqual((self.thumb(), self.record()), (THUMB, RECORD), change)
        self.resize(SMALL, PREVIEW)
        self.resize((0x1CE49000, 5), PREVIEW)  # a stock photo fills the preview buffer next
        self.assertEqual((self.thumb(), self.record()), (THUMB, RECORD))
        self.resize(SMALL, PREVIEW)
        for word in set(range(30)) - {0, 1, 2, 4, 5, 6}:
            words = list(THUMB)
            words[word] += 1
            self.assertEqual(self.thumb(words), tuple(words), word)
        for word in (2, 4, 5, 6):  # list and output addresses differ between the photo modes
            words = list(THUMB)
            words[word] += 1
            self.assertEqual(self.thumb(words)[21], 696, word)
        for word in range(10):
            words = list(RECORD)
            words[word] += 1
            self.assertEqual(self.record(words), tuple(words), word)
        for address in ((PREVIEW[0], 3), (PREVIEW[0] + 32, 2)):
            self.assertEqual(self.record(address=address), RECORD)

    def test_a_reused_buffer_forgets_the_crop(self):
        self.note(PHOTO)
        self.note(PHOTO, 0)
        self.resize(PHOTO, PREVIEW)
        self.assertEqual(self.record(), RECORD)
        buffers = [(0x10000000 + i * 0x100000, 3) for i in range(3)]
        previews = [(0x1C840000, 5), (0x1CE49000, 5)]
        for shot in range(40):
            crop = shot % 5 != 3
            self.note(buffers[shot % 3], 3024 if crop else 0)
            self.resize(buffers[shot % 3], previews[shot % 2])
            self.assertEqual(self.record(address=previews[shot % 2]), XPAN_RECORD if crop else RECORD, shot)

    def test_cancelled_photos_never_block_the_newest(self):
        for i in range(100):
            photo = (0x10000000 + i * 0x1000, 3)
            self.note(photo)
            self.assertEqual(self.height(photo), 3024, i)
        self.note((0, 0))
        self.assertEqual(self.height((0, 0)), 0)

    def test_hooks_replay_canons_instructions(self):
        extension = json.loads((TOOLS / "xpan-preview-hooks.json").read_text())
        thumb = {"push {r4,lr}": "10b5", "mov r4,r0": "0446", "mov r1,r4": "2146", "movs r2,#48": "3022",
                 "ldr r0,[r4,#12]": "e068", "ldrd r1,r2,[r4]": "d4e90012", "subs r0,r0,#1": "401e",
                 "mov r0,sp": "6846", "add sp,#124": "1fb0", "pop {r4,r5,r6,r7,pc}": "f0bd"}
        asm = re.sub(r"/\*.*?\*/", "", (XPAN / "preview_fix_hooks.S").read_text(), flags=re.S)
        bodies = {}
        for hook in extension["hooks"]:
            name = hook["destination_symbol"]
            bodies[hook["va"]] = [l.strip() for l in asm.split(name + ":")[1].split(".size")[0].splitlines() if l.strip()]
            if "resume_thumb" in hook:
                self.assertEqual(hook["resume_thumb"], (hook["va"] + hook["length"]) | 1)
                self.assertEqual(bodies[hook["va"]][-1], f"ldr pc,=0x{hook['resume_thumb']:08x}")
        original = {h["va"]: h["original_bytes"] for h in extension["hooks"]}
        # Job entry: mov r1,r0 becomes mov r1,r4 after the call, and the literal load keeps its value.
        self.assertEqual(original[0xE0CD95EA], "10b5" "0446" "0146" "1848" "3022")
        self.assertEqual(bodies[0xE0CD95EA][:-1], ["push {r4,lr}", "mov r4,r0", "bl xpan_preview_resize", "mov r1,r4",
                                                   "ldr r0,=0x00183870", "movs r2,#48"])
        tail = bodies[0xE0CD87D6]
        self.assertEqual(tail[:5], ["mov r0,sp", "bl xpan_preview_thumb", "mov r0,sp", "ldr r3,=0xe0d06775", "blx r3"])
        self.assertEqual(original[0xE0CD87D6], thumb["mov r0,sp"] + "2df0ccff" + "".join(thumb[l] for l in tail[5:]))
        encode = bodies[0xE0CD8C7C]
        self.assertEqual(encode[:4], ["mov r0,r4", "mov r1,r5", "bl xpan_preview_record", "mov r4,r0"])
        self.assertEqual(original[0xE0CD8C7C], "".join(thumb[l] for l in encode[4:-1]))

    def test_only_crop_builds_carry_the_hooks(self):
        names = lambda hooks: {h["destination"] for h in hooks if "preview_" in h["destination"]}
        self.assertEqual(len(names(feature_contract.load_hooks()[1])), 3)
        for extra in ("record-indicator-hooks.json", "screenshot-hooks.json"):
            self.assertEqual(names(feature_contract.load_hooks(optional_extensions=(extra,), crop=False)[1]), set())

    def test_the_main_encoder_notes_both_pictures_first(self):
        source = (XPAN / "jpeg_crop.c").read_text()
        for role, low, high in (("primary", "0x10u", "0x14u"), ("secondary", "0x18u", "0x1cu")):
            body = source[source.index(f"CODE uint32_t xpan_jpeg_crop_{role}"):].split("\n}", 1)[0]
            note = f"xpan_preview_note(read_word(job+{low}),read_word(job+{high}),selected==param?0u:XPAN_LARGE_HEIGHT)"
            self.assertLess(body.index(note), body.index(f"return xpan_jpeg_original_{role}(job,selected)"))

    def test_the_fix_never_writes_to_a_picture(self):
        code = re.sub(r"/\*.*?\*/", "", (XPAN / "preview_fix.c").read_text(), flags=re.S)
        self.assertNotIn("uintptr_t", code)
        self.assertNotRegex(code, r"0x[0-9a-fA-F]{6,}")


if __name__ == "__main__":
    unittest.main()
