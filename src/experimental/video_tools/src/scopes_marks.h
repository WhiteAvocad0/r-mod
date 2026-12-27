/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SCOPES_MARKS_H
#define R5_SCOPES_MARKS_H
#include <stdint.h>
#include "scopes_marks_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Part of --video-menu: shows in the live picture which part of it the diagram counts apart (scopes_marks.c). */
struct scopes_mark {
    uint32_t kind;       /* Canon's number of the object, 0: nothing is marked */
    uint32_t x, y, w, h; /* in points of the display; h is 0 for a line */
};
struct scopes_marks_state { /* worker */
    struct scopes_mark before, shown;     /* at the last tick; what Canon has been told */
    uint32_t made, pause;                 /* 1: something was marked since the start; ticks until Canon is asked for our objects again */
    uint32_t requests, wait;              /* redraws still to ask for, ticks until the next one */
};
extern struct scopes_marks_state scopes_marks_state;
#endif
