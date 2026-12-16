#ifndef R5_XPAN_PREVIEW_FIX_H
#define R5_XPAN_PREVIEW_FIX_H
#include <stdint.h>
#include "geometry.h"
/* Issue #34: the preview (MPF) and the 160x120 thumbnail inside an XPan JPEG.
 *
 * Canon makes both from one 1920x1080 picture, MpfYuv, and fills MpfYuv in one of two ways (ROM 2.2.1, E0171FD6):
 *  - RAW+JPEG: the main encoder also writes the photo at a quarter of its size into MpfWork (E0CD986C, out job+24),
 *    and StlEncResizeMpf1 scales 1152 rows of that by 15/16 (E0CD9392, record E1D55810).
 *  - JPEG only: StlEncResizeMpf1 scales 4608 rows of the full-size picture itself, the main encoder's own input
 *    (E0CD925C, record E1D55EB0).
 * Both read the stock 16:9 height. The XPan crop fills only 3024 of 4608 rows, so in both cases MpfYuv holds the
 * photo in its first 3024 * 15 / 64 = 708 rows and old memory below.
 *
 * Nothing here writes to a picture. The two readers of MpfYuv are told how many of its rows are real:
 *  - the preview encoder E0CD8C50 gets a copy of its 16:9 record with the real height (1920x704), so the preview has
 *    the photo's own shape, as the photo itself does;
 *  - the thumbnail resize E0CD870A reads 696 rows instead of 1080 and writes 58 rows from row 31 instead of 90 from
 *    row 15. Canon has already cleared the thumbnail to black.
 *
 * Which pictures are cropped is followed by address, because the steps share no job id: the main encoder's hooks
 * (jpeg_crop.c) note its input and its small output, step E0CD95EA passes that on from input to MpfYuv, and the two
 * readers look MpfYuv up. Every main encode and every resize rewrites the note of the buffer it fills, so a stock
 * photo in a reused buffer clears it. One engine lock orders these steps for each buffer. */
#define PREVIEW_WIDTH 1920u
#define PREVIEW_HEIGHT 1080u
#define PREVIEW_ASPECT_16_9 3u
#define PREVIEW_SLOTS 8u
#define PREVIEW_THUMB_WORDS 30u
enum preview_thumb_word { /* the engine request E0CD870A builds */
    PREVIEW_THUMB_IN = 0, PREVIEW_THUMB_OUT_ROW = 14, PREVIEW_THUMB_ROWS = 21,
};

/* Rows of a 1920x1080 preview that a photo of `height` rows fills; 0 for a stock one. */
uint32_t xpan_preview_rows(uint32_t height);
/* The picture at this bus address now has `height` rows of the crop; 0: a stock picture. */
void xpan_preview_note(uint32_t low, uint32_t high, uint32_t height);
uint32_t xpan_preview_height(uint32_t low, uint32_t high);

/* Called by preview_fix_hooks.S. The job: mode, tier, aspect, -, in (2 words), -, -, out (2 words). */
void xpan_preview_resize(const uint32_t *job);
void xpan_preview_thumb(uint32_t *request);
const uint32_t *xpan_preview_record(const uint32_t *record, const uint32_t *job);
void xpan_preview_resize_entry(void);
void xpan_preview_thumb_entry(void);
void xpan_preview_encode_entry(void);
#endif
