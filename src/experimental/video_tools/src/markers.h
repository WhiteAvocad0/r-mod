/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_MARKERS_H
#define R5_MARKERS_H
#include <stdint.h>
#include "markers_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Opt-in --marker-lines and --marker-frame: yellow lines over the live picture that help with framing. They are only on
 * the camera's screens, never in a photo or a movie.
 *
 * Which lines, fixed when the image is built:
 *   R5_MARKER_LINES  sum of MARKERS_CENTER (a cross on the middle) and MARKERS_GRID (thirds); 0: none
 *   R5_MARKER_FRAME  the ratio, width : height in thousandths, whose edges are shown (2390 is 2.39:1); 0: none
 *
 * They are there all the time. In an image with --scopes too, an entry of Canon's menu switches them (video_menu.h).
 *
 * How they get onto the screen: Canon has a layer for the AF frames. Its task DrawFrame walks through a table of ten
 * objects and draws each one. markers_hook.S stands in front of that loop and hands it a longer table: our lines first,
 * then Canon's ten, so that an AF frame lies on top of a line. Canon's own code does all of the drawing.
 *
 * Two tasks share the list. The worker (sound_worker.c, every 20 ms) looks where the picture is, plans the lines
 * (markers_plan.c) and asks Canon to draw the layer again. The hook, on Canon's DrawFrame task, copies the finished list.
 * Neither waits for the other: "turn" says whether the list is whole, and a draw that comes too early shows Canon's ten.
 *
 * Changed in Canon's memory: the one word CANON_DRAW_FRAME_REQUEST, which asks for a redraw as Canon does itself.
 *
 * No lines are shown while a photo is magnified (Canon then keeps the place of the whole picture, so the lines would be
 * wrong), in playback, or on an HDMI screen. A magnified movie keeps its lines. */
#define MARKERS_CENTER 1u
#define MARKERS_GRID 2u
#define MARKERS_BOXES 8u /* cross 2, thirds 4, frame 2 */

/* ---- where the lines go (markers_plan.c): numbers only ---- */
struct markers_picture {
    uint32_t canvas_w, canvas_h; /* the display: 1024 x 682 on the rear screen, 1600 x 1200 in the viewfinder */
    uint32_t x, y, w, h;         /* the part of the live picture on it that is recorded */
};
struct markers_box {
    uint16_t x, y, w, h; /* one line, always inside the picture; its thickness is the shorter side */
};
/* All lines for this picture. Returns how many, at most MARKERS_BOXES. */
uint32_t markers_plan(const struct markers_picture *picture, struct markers_box *boxes);

/* ---- what Canon's loop reads ---- */
struct markers_line {
    uint32_t x0, y0, x1, y1; /* both ends */
    uint8_t colour, thickness, unused[2];
};
struct markers_entry {
    uint32_t type, item, visible; /* item: address of a markers_line, or of an object of Canon's */
};
struct markers_table {
    uint32_t entries, count; /* Canon's r5 and r6 at the hook */
};
#define MARKERS_CANON_ENTRIES 10u

struct markers_drawing {
    uint32_t count, canvas_w, canvas_h;
    struct markers_line line[MARKERS_BOXES];
};
struct markers_look {
    uint32_t shown; /* 1: there is a picture, and lines may stand on it */
    struct markers_picture picture;
};
struct markers_state {
    uint32_t turn;                    /* odd while the worker writes "published" */
    struct markers_drawing published; /* worker writes, DrawFrame task copies */
    struct markers_drawing drawn;     /* DrawFrame task only, as the next one */
    struct markers_entry entries[MARKERS_BOXES + MARKERS_CANON_ENTRIES];
    struct markers_look before, used; /* worker only, as all below: the last look, and the one that the list was made for */
    uint32_t requests, wait, any;     /* redraws still to ask for, ticks until the next one, 1 after the first line */
};
extern struct markers_state markers_state;

void markers_draw(struct markers_table *table); /* DrawFrame task, from markers_hook.S at each draw of the layer */
#endif
