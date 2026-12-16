"""Issue #34: the preview and thumbnail inside an XPan JPEG show the picture between black bars, not old memory."""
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

# The request Canon's E0CD9392 builds for 16:9 Large: its code run from the ROM in an emulator, 16 December 2026.
IN, OUT = (0x1C840000, 5), (0x078A0000, 2)
STOCK = (*IN, 0, 0, *OUT, 0, 0, 1920, 0, 1920, 0, 0, 0, 0, 640, 640, 640, 2, 0, 0, 1152, 0, 1, 1, 1, 1, 15, 16, 0)
ROW, WINDOW = 3840, 2
FILL = ctypes.CFUNCTYPE(None, ctypes.c_uint32, ctypes.c_uint32)


class Plan(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("skip", "read", "top", "rows")]


class PreviewTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.path = Path(cls.tmp.name) / "mpf.so"
        subprocess.run([find_host_cc(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        str(XPAN / "mpf_letterbox.c"), "-o", str(cls.path)], check=True, capture_output=True, text=True)
        cls.lib = ctypes.CDLL(str(cls.path))
        cls.lib.xpan_mpf_apply.argtypes = [ctypes.POINTER(ctypes.c_uint32), ctypes.c_uint32, FILL]

    def setUp(self):
        for slot in range(4):  # empty the table: take every buffer a test may have left
            self.run_request(list(STOCK), window=0)
        self.source(*IN, 0)

    def source(self, low, high, height=3024):
        self.lib.xpan_mpf_source(ctypes.c_uint32(low), ctypes.c_uint32(high), ctypes.c_uint32(height))

    def run_request(self, words, window=WINDOW):
        request, fills = (ctypes.c_uint32 * 30)(*words), []
        changed = self.lib.xpan_mpf_apply(request, window, FILL(lambda a, n: fills.append((a, n))))
        return changed, list(request), fills

    def unchanged(self, words, **kw):
        self.assertEqual(self.run_request(list(words), **kw), (0, list(words), []))

    def test_an_xpan_preview_reads_only_written_rows_and_fills_the_rest(self):
        self.source(*IN)
        changed, got, fills = self.run_request(STOCK)
        want = list(STOCK)
        want[0], want[14], want[21] = IN[0] + 2 * ROW, 186, 752
        self.assertEqual((changed, got), (1, want))
        base = 0x60000000 | OUT[0]
        self.assertEqual(fills, [(base, 186 * ROW), (base + 891 * ROW, 189 * ROW)])
        # 752 of the 756 written rows, at 15/16, exactly between the two bars
        self.assertEqual((752 * 15 % 16, 752 * 15 // 16), (0, 891 - 186))
        self.unchanged(STOCK)  # once per photo

    def test_every_wider_ratio_stays_inside_the_preview(self):
        plan = Plan()
        for height in range(8, 4608, 8):
            if not self.lib.xpan_mpf_plan(height, ctypes.byref(plan)):
                self.assertLess(height // 4, 16)
                continue
            written = height // 4
            self.assertLessEqual(plan.skip + plan.read, written, height)
            self.assertLess(written - plan.read, 16)
            self.assertEqual((plan.read % 16, plan.read * 15 // 16), (0, plan.rows))
            self.assertLessEqual(plan.top + plan.rows, 1080)
            self.assertLessEqual(abs(1080 - plan.rows - 2 * plan.top), 3, "centred")
        for height in (0, 4, 3025, 4608, 5464):
            self.assertFalse(self.lib.xpan_mpf_plan(height, ctypes.byref(plan)), height)

    def test_everything_else_runs_as_canon_built_it(self):
        self.unchanged(STOCK)  # no XPan photo was written to that buffer
        self.source(*IN)
        self.source(*IN, 0)  # a stock photo took the buffer over
        self.unchanged(STOCK)
        for other in ((0x1CE49000, 5), (IN[0], 4)):
            self.source(*other)
            self.unchanged(STOCK)
            self.unchanged((*other, *STOCK[2:]), window=0)
        for window in (0, 1, 0x10000002):
            self.source(*IN)
            self.unchanged(STOCK, window=window)
        for word in set(range(30)) - {0, 1, 4, 5}:
            self.source(*IN)
            words = list(STOCK)
            words[word] += 1
            self.unchanged(words)
        for low, high in ((OUT[0], 3), (OUT[0], 1), (OUT[0] + 16, 2), (0, 2), (0x0FF00000, 2), (0x178A0000, 2)):
            self.source(*IN)
            words = list(STOCK)
            words[4:6] = low, high
            self.unchanged(words)

    def test_the_last_byte_that_fits_the_window(self):
        for low, fits in ((0x10000000 - 1080 * ROW, 1), (0x10000000 - 1080 * ROW + 32, 0)):
            self.source(*IN)
            words = list(STOCK)
            words[4] = low
            self.assertEqual(self.run_request(words)[0], fits)

    def test_buffers_are_tracked_separately_and_the_table_never_sticks(self):
        buffers = [(0x10000000 + i * 0x100000, 5) for i in range(9)]
        for pair in buffers[:4]:
            self.source(*pair)
        for pair in reversed(buffers[:4]):
            self.assertEqual(self.run_request((*pair, *STOCK[2:]))[0], 1)
        for pair in buffers:  # nine cancelled photos
            self.source(*pair)
        self.assertEqual(self.run_request((*buffers[-1], *STOCK[2:]))[0], 1, "the newest photo is always known")
        for pair in buffers:
            self.run_request((*pair, *STOCK[2:]))

    def test_the_hook_replays_canons_tail(self):
        extension = json.loads((TOOLS / "xpan-preview-hooks.json").read_text())
        (hook,) = extension["hooks"]
        self.assertEqual((hook["va"], hook["length"]), (0xE0CD94B2, 12))
        before = bytes.fromhex(hook["original_bytes"])
        # mov r0,sp | bl | add sp,#120 | ldmia.w sp!,{r4-r8,pc}; the BL target is decoded from its bytes
        h1, h2 = (int.from_bytes(before[i:i + 2], "little") for i in (2, 4))
        s, j1, j2 = h1 >> 10 & 1, h2 >> 13 & 1, h2 >> 11 & 1
        offset = (1 - (j1 ^ s)) << 23 | (1 - (j2 ^ s)) << 22 | (h1 & 1023) << 12 | (h2 & 2047) << 1
        target = hook["va"] + 2 + 4 + offset - (s << 24)
        self.assertEqual((before[:2].hex(), before[6:].hex()), ("6846", "1eb0bde8f081"))
        asm = re.sub(r"/\*.*?\*/", "", (XPAN / "mpf_letterbox_hook.S").read_text(), flags=re.S)
        body = [l.strip() for l in asm.split("xpan_mpf_resize_entry:")[1].split(".size")[0].splitlines() if l.strip()]
        self.assertEqual(body, ["mov r0,sp", "bl xpan_mpf_letterbox", "mov r0,sp", f"ldr r3,=0x{target | 1:08x}", "blx r3",
                                "add sp,#120", "ldmia.w sp!,{r4-r8,pc}"])
        self.assertIn(hex(target & ~4095), extension["source_guard_pages"])

    def test_only_crop_builds_carry_the_hook(self):
        names = lambda hooks: [h["destination"] for h in hooks]
        self.assertIn("xpan_mpf_resize_entry", names(feature_contract.load_hooks()[1]))
        for extra in ("record-indicator-hooks.json", "screenshot-hooks.json"):
            _, hooks, _ = feature_contract.load_hooks(optional_extensions=(extra,), crop=False)
            self.assertNotIn("xpan_mpf_resize_entry", names(hooks))

    def test_step_one_reports_every_photo_before_canon_writes_the_buffer(self):
        source = (XPAN / "jpeg_crop.c").read_text()
        body = source[source.index("CODE uint32_t xpan_jpeg_crop_secondary"):].split("\n}", 1)[0]
        self.assertLess(body.index("xpan_mpf_source(read_word(job+0x18u),read_word(job+0x1cu),selected==param?0u:XPAN_LARGE_HEIGHT)"),
                        body.index("return xpan_jpeg_original_secondary(job,selected)"))


if __name__ == "__main__":
    unittest.main()
