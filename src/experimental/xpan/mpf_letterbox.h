#ifndef R5_XPAN_MPF_LETTERBOX_H
#define R5_XPAN_MPF_LETTERBOX_H
#include <stdint.h>
#include "geometry.h"
/* Issue #34: the 1920x1080 preview (MPF) and the 160x120 thumbnail inside an XPan JPEG.
 *
 * Canon makes them in steps (ROM 2.2.1; buffer addresses from the owner's camera log):
 *  1. The main encoder also writes the picture at a quarter of its height, 1920 wide, into an MpfWork buffer
 *     (E0CD986C, the jpeg_crop secondary hook; out address job+24). Stock 16:9 fills 4608/4 = 1152 rows. The XPan
 *     crop fills 3024/4 = 756, and the rows below keep old memory.
 *  2. StlEncResizeMpf1 (E0CD9392) scales all 1152 rows by 15/16 into the 1920x1080 MpfYuv buffer.
 *  3. The thumbnail (E0CD870A) and the preview encoder (E0CD8C50) both read MpfYuv in full.
 * So the fix belongs to step 2: read only rows that were written, put them in the middle, and clear the rest.
 *
 * The hook is the tail of step 2 (E0CD94B2), where the complete request for the resize engine (E0D06774) lies on
 * Canon's stack. Only that request changes, no Canon table and no global: input address (+0), destination row (+56,
 * which E0D06440 adds as row * width * 2 bytes; stock 0) and the rows to read (+84).
 *
 * It changes only a request that equals the stock 16:9 Large one in every word, whose input is a buffer that step 1
 * just filled with the XPan crop, and whose output the CPU can reach. Anything else runs as Canon built it.
 *
 * Reach: a bus address is channel:offset. E000BC34 sets the CPU windows at power-on, window 6 (0x60000000, uncached)
 * to channel 2 offset 0; E091BFAC converts the same way and reads them from 0xD2144080 + 4 * window. MpfYuv was at
 * 2:078A0000. Step 1's buffers (5:1C840000) have no window, which is why the bars can't be drawn there.
 * Black is all zero bytes: Canon clears the thumbnail's own bars with that word (E0CD885E), same pixel format. */
#define MPF_WIDTH 1920u
#define MPF_HEIGHT 1080u
#define MPF_ROW_BYTES (MPF_WIDTH * 2u)
#define MPF_STOCK_ROWS (XPAN_STOCK_LARGE_HEIGHT / 4u)
#define MPF_REQUEST_WORDS 30u
#define MPF_OUT_CHANNEL 2u
#define MPF_CPU_WINDOW UINT32_C(0x60000000)
#define MPF_WINDOW_REGISTER UINT32_C(0xd2144098) /* 0xD2144080 + 4 * 6 */
#define MPF_WINDOW_VALUE 2u                      /* offset 0, channel 2 */
#define MPF_WINDOW_BYTES UINT32_C(0x10000000)
#define MPF_SLOTS 4u

enum mpf_request_word {
    MPF_IN_LOW = 0, MPF_IN_HIGH = 1, MPF_OUT_LOW = 4, MPF_OUT_HIGH = 5, MPF_OUT_ROW = 14, MPF_READ_ROWS = 21,
};
/* Where a picture of `height` rows goes. All rows are whole: the engine's 15/16 needs a multiple of 16. */
struct mpf_plan {
    uint32_t skip, read, top, rows; /* unread rows above, rows to read, black rows above, picture rows */
};

uint32_t xpan_mpf_plan(uint32_t height, struct mpf_plan *out);
/* Step 1, from the jpeg_crop secondary hook: which buffer it writes, and the cropped height (0: stock picture). */
void xpan_mpf_source(uint32_t low, uint32_t high, uint32_t height);
/* 1 when the request was changed; fills the bars through `fill` first. */
uint32_t xpan_mpf_apply(uint32_t *request, uint32_t window, void (*fill)(uint32_t address, uint32_t bytes));
/* Step 2, from mpf_letterbox_hook.S. */
void xpan_mpf_letterbox(uint32_t *request);
void xpan_mpf_resize_entry(void);
#endif
