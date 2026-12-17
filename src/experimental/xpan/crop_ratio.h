#ifndef R5_CROP_RATIO_H
#define R5_CROP_RATIO_H
#include <stdint.h>
#include "geometry.h"
/* Opt-in --crop-ratio camera: the ratio of the XPan crop, chosen in the camera.
 *
 * WHAT CHANGES. The crop keeps the sensor's full width (8192) and its centre; only the height changes. A height is a
 * multiple of 16 from 2048 (4.00:1) to 4592 (1.78:1). 16 keeps every derived number whole: the encoder's 8-row strips,
 * Canon's quarter-size copy, a top that is 4 modulo 8 as in Canon's own crops, and an even live view and review band.
 * 4608 is Canon's own 16:9. Everything derived from a height is in one struct crop_geometry, made before it is used:
 * the JPEG encoder's record, the two ROI records, the preview encoder's record, the live view rows, the review band and
 * the label. The crop's hooks take their numbers from crop_ratio_active().
 *
 * ONE SWITCH. The hooks run at different moments of a photo (develop, encode, preview, file), so a photo must never see
 * two heights: the encoder would read rows the crop never filled. crop_ratio_set therefore changes one pointer, and only
 * while Canon has no photo in work. Its job state [0xA0D4] | [0xA0D8] (combo_capture.h) is nonzero from a photo's
 * CreateJob until its file is written, for a burst until the last one. The reads and the store run with interrupts off,
 * so no task of this core comes between them. The other core still could, within those few instructions; a photo's hooks
 * read the numbers only later, when it is developed, so it sees the new height everywhere. A refused change changes
 * nothing. Two slots take turns, so a record handed
 * out just before a change keeps its numbers until the change after it.
 *
 * KEY. The Quick Control screen with live view is DlgLiveViewUnavi, event handler E0B44620 (handle, ?, event r2, ...).
 * Its state is at 0x359B8: +8 the dialog, +12 the selected item, +40 nonzero while the screen fades. On the aspect item
 * (52) Canon does nothing with INFO (event 0x1000000E: E061DC98(52, 1) is 0). The hook at the handler's entry only looks
 * at the event; every event goes on to Canon unchanged. One INFO press takes the next entry of crop_ratio_stops, and
 * after the last one the ratio typed in the menu (crop_menu.h), if 16:9 (XPan) is the selected aspect.
 *
 * LABEL. Canon's string getter already serves the mod's text for that item (q_label.c). Canon draws a label again only
 * when its string id differs from the one it keeps at 0x3C260 (E061E998), and the id stays 271. So the step clears that
 * word, only if it holds 271, and calls Canon's refresh of this screen, E0B451F6(1), as the handler itself does after a
 * key. Canon then draws the label and stores the id again (E061EA0C). */
#define CROP_RATIO_MIN_HEIGHT 2048u
#define CROP_RATIO_MAX_HEIGHT 4592u
#define CROP_RATIO_STEP 16u
#define CROP_RATIO_ROWS 12u
#define CROP_RATIO_LABEL_BYTES 16u
#define CROP_RATIO_STOPS 5u

#define CROP_RATIO_EVENT_INFO UINT32_C(0x1000000e)
#define CROP_RATIO_DIALOG UINT32_C(0x000359c0)
#define CROP_RATIO_ITEM UINT32_C(0x000359c4)
#define CROP_RATIO_FADE UINT32_C(0x000359e0)
#define CROP_RATIO_ITEM_ASPECT 52u
#define CROP_RATIO_LABEL_ID UINT32_C(0x0003c260)
#define CROP_RATIO_STRING_ID 271u
#define CROP_RATIO_REFRESH UINT32_C(0xe0b451f7)
#define CROP_RATIO_GUI_OWNER UINT32_C(0x000171dc) /* gui_crop.c */
#define CROP_RATIO_GUI_ASPECT 0x18c0u             /* xpan_review_gate.h, a byte */
#define CROP_RATIO_GUI_WIDTH 0x22b4u
#define CROP_RATIO_GUI_HEIGHT 0x22b8u
/* Canon's busy words (shutter_count.h): capture job main and sub bits, RecState, GUI develop state. */
#define CROP_RATIO_JOB_MAIN UINT32_C(0x0000a0d4)
#define CROP_RATIO_JOB_SUB UINT32_C(0x0000a0d8)
#define CROP_RATIO_REC_STATE UINT32_C(0x00016dd4)
#define CROP_RATIO_DEVELOP UINT32_C(0x00017454)

struct crop_geometry {
    uint32_t height;
    uint32_t jpeg[20], roi_a[12], roi_b[12]; /* jpeg_crop.c */
    uint32_t preview[10];                    /* preview_fix.c */
    char label[CROP_RATIO_LABEL_BYTES];      /* q_label.c */
    uint32_t rows[CROP_RATIO_ROWS][12];      /* live view; not used for XPan's own height */
};
extern const uint16_t crop_ratio_stops[CROP_RATIO_STOPS];

const struct crop_geometry *crop_ratio_active(void);
const uint32_t *crop_ratio_row(uint32_t index); /* the active projected live view row of a frame row case */
uint32_t crop_ratio_height_ok(uint32_t height);
/* 1 when the height is active on return; 0 when it is not one of the heights or Canon is busy. GUI task only. */
uint32_t crop_ratio_set(uint32_t height);
/* The same for the stored setting, once after the start (crop_store.h, worker task). 1 also when the user was first:
 * then nothing changes. 0: try again. */
uint32_t crop_ratio_restore(uint32_t height, uint32_t typed);
uint32_t crop_ratio_kept(void); /* the typed height in the INFO steps, or 0 */
void crop_ratio_keep(uint32_t height); /* a typed height joins the INFO steps */
uint32_t crop_ratio_divide(uint32_t n, uint32_t d);
/* The automatic review may draw after the file is written. xpan_authority.c marks the height when a photo is developed,
 * while it is still in work; review_crop.c draws the newest photo's band from it. */
void crop_ratio_mark_shot(void);
uint32_t crop_ratio_shot_height(void);
void crop_ratio_key(uint32_t event); /* crop_ratio_hook.S, GUI task */
void crop_ratio_entry(void);
#endif
