/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CANON_HISTOGRAM_H
#define R5_CANON_HISTOGRAM_H
#include <stdint.h>
#include "live_dialog.h"
#include "canon_histogram_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Part of --video-menu, the row "Canon Histogram": while a diagram of R Mod's is on the display, Canon's own histogram is taken away there, and it comes
 * back when the diagram goes. Otherwise the two would stand side by side over the picture.
 *
 * Canon has its histogram in a dialog of its own, which it hides and shows with each menu. R Mod calls the same function of Canon's, on the same task, with
 * one of Canon's timers. Nothing in Canon's memory is written and no code is changed. Which histogram it is, how large, and on which pages of INFO stays
 * Canon's choice, and Canon goes on counting. After power off all is as before.
 *
 *   away       as soon as a diagram is expected, not only when it stands there: it needs some tenths of a second after the live view has begun
 *   back       0.2 s after the diagram went, for whatever reason. A diagram that only begins anew does not let the histogram flash
 *   back too   when a diagram was expected for 3 s in all and did not come. Then nothing is expected any more until one was seen
 *
 * Canon shows its histogram again itself after each menu; then it stands there for one or two pictures and goes. */
#define CANON_HISTOGRAM_BACK 10u  /* ticks */
#define CANON_HISTOGRAM_WAIT 150u /* ticks */
#define CANON_HISTOGRAM_ROW 66u   /* "O" of its row in the log (live_dialog.c), Canon's number of the dialog. D: it is away because of us */

struct canon_histogram_state {
    struct live_dialog request; /* only its request to Canon's GUI task is used. .dialog: Canon's dialog that is away because of us, or 0 */
    uint32_t gone;              /* worker: ticks since a diagram was there or expected */
    uint32_t waited;            /* worker: ticks without both since a diagram was seen */
    volatile uint32_t coming;   /* worker: a diagram is expected */
};
extern struct canon_histogram_state canon_histogram_state;
#endif
