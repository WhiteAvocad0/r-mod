/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_MARKERS_H
#define R5_MARKERS_H
#include <stdint.h>
#include "markers_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Opt-in --marker-lines and --marker-frame: lines and masks over the live picture that help with framing. They are only on
 * the camera's screens, never in a photo or a movie.
 *
 * Start values, in yellow:
 *   R5_MARKER_LINES  sum of 1 (a cross on the middle) and 2 (thirds); 0: none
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
 * Changed in Canon's memory: CANON_DRAW_FRAME_REQUEST for a redraw, and with --video-menu, where masks can be chosen, two
 * free entries of each palette.
 *
 * No lines are shown while a photo is magnified (Canon then keeps the place of the whole picture, so the lines would be
 * wrong), in playback, or on an HDMI screen. A magnified movie keeps its lines. */
/* ---- choices and calculation ---- */
enum { MARKERS_OFF, MARKERS_YELLOW, MARKERS_BLUE, MARKERS_GREEN, MARKERS_RED, MARKERS_BLACK, MARKERS_GRAY, MARKERS_WHITE,
       MARKERS_MASK_100, MARKERS_MASK_75, MARKERS_MASK_50, MARKERS_MASK_25, MARKERS_COLOURS };
enum { MARKERS_PANEL = 1, MARKERS_FINDER = 2 };                         /* bits of show: rear screen, viewfinder */
enum { MARKERS_CROSS_1, MARKERS_CROSS_2, MARKERS_DOT_1, MARKERS_DOT_2, MARKERS_CENTER_TYPES };
enum { MARKERS_4_3, MARKERS_13_9, MARKERS_14_9, MARKERS_16_9, MARKERS_1375, MARKERS_166, MARKERS_175, MARKERS_185, MARKERS_190,
       MARKERS_235, MARKERS_239, MARKERS_9_16, MARKERS_4_5, MARKERS_2_1, MARKERS_1_1, MARKERS_CUSTOM, MARKERS_RATIOS };
enum { MARKERS_SIDE_80, MARKERS_SIDE_88, MARKERS_SIDE_90, MARKERS_SIDE_93, MARKERS_SIDE_95, MARKERS_AREA_80, MARKERS_AREA_90,
       MARKERS_AREA_925, MARKERS_AREA_95, MARKERS_PERCENTS };
enum { MARKERS_PIXEL, MARKERS_AREA_RATIO, MARKERS_AREA_MAGNIFIED, MARKERS_SIZE_METHODS };
enum { MARKERS_WHOLE, MARKERS_OF_1, MARKERS_OF_2, MARKERS_REFERENCES };
enum { MARKERS_CENTER, MARKERS_UPPER_LEFT, MARKERS_ON_1, MARKERS_ON_2, MARKERS_PLACE_METHODS };
#define MARKERS_USERS 3u

/* Only the choices of the build start with a colour. The menu begins with the same ones (video_settings.c) */
#if defined(R5_MARKER_LINES) && defined(R5_MARKER_FRAME)
#define MARKERS_START_CENTER ((R5_MARKER_LINES & 1) ? MARKERS_YELLOW : MARKERS_OFF)
#define MARKERS_START_GRID ((R5_MARKER_LINES & 2) ? MARKERS_YELLOW : MARKERS_OFF)
#define MARKERS_START_ASPECT (R5_MARKER_FRAME ? MARKERS_YELLOW : MARKERS_OFF)
#if R5_MARKER_FRAME == 0 || R5_MARKER_FRAME == 2390
#define MARKERS_START_RATIO MARKERS_239
#elif R5_MARKER_FRAME == 1850
#define MARKERS_START_RATIO MARKERS_185
#elif R5_MARKER_FRAME == 1000
#define MARKERS_START_RATIO MARKERS_1_1
#elif R5_MARKER_FRAME == 800
#define MARKERS_START_RATIO MARKERS_4_5
#elif R5_MARKER_FRAME == 562
#define MARKERS_START_RATIO MARKERS_9_16
#else
#error "unknown frame ratio"
#endif
#else /* an image without markers: only the places in the settings file are there */
#define MARKERS_START_CENTER MARKERS_OFF
#define MARKERS_START_GRID MARKERS_OFF
#define MARKERS_START_ASPECT MARKERS_OFF
#define MARKERS_START_RATIO MARKERS_239
#endif

struct markers_ratio { uint16_t choice, wide, high; };
struct markers_user {
    uint16_t colour, size_by, area, magnification;
    uint16_t width, height;
    struct markers_ratio ratio;
    uint16_t place_by;
    int16_t x, y;                       /* Center: from the middle, y upwards */
    int16_t left, top;                  /* Upper left: from the corner */
};
struct markers_settings {
    uint16_t show;
    uint16_t center, center_type, horizontal, vertical, grid;
    uint16_t aspect, safe, safe_on_aspect, safe_percent;
    struct markers_ratio ratio;
    struct markers_user user[MARKERS_USERS];
};
struct markers_picture {
    uint32_t canvas_w, canvas_h;        /* the display, W x H */
    uint32_t x, y, w, h;                /* the picture on it */
};
struct markers_box { uint16_t x, y, w, h, colour; };
#define MARKERS_BOXES 28u /* aspect 2, safe area 4, grid 4, lines 2, center 4, three user markers of 4 */

extern const struct markers_settings markers_start;
void markers_choices(struct markers_settings *settings);
uint32_t markers_check(struct markers_settings *settings); /* how many values were put back to their start values */
/* All boxes in drawing order, at most MARKERS_BOXES. The choices have been through markers_check(). */
uint32_t markers_plan(const struct markers_settings *settings, const struct markers_picture *picture, struct markers_box *boxes);

/* ---- what Canon's loop reads ---- */
struct markers_item {
    uint32_t place[4]; /* line: both ends. Rectangle: x, y, width, height */
    uint8_t look[4];   /* line: colour, thickness. Rectangle: outline only, fill, line colour, thickness */
};
struct markers_entry {
    uint32_t type, item, visible; /* item: address of a markers_item, or of an object of Canon's */
};
struct markers_table {
    uint32_t entries, count; /* Canon's r5 and r6 at the hook */
};
#define MARKERS_CANON_ENTRIES 10u

struct markers_drawing {
    uint32_t count, canvas_w, canvas_h;
    uint32_t type[MARKERS_BOXES];
    struct markers_item item[MARKERS_BOXES];
};
struct markers_look {
    struct markers_settings settings;
    uint8_t shown, fallback; /* lines may stand here, and whether the two extra shades need 50 % instead */
    struct markers_picture picture;
};
struct markers_state {
    uint32_t turn;                    /* odd while the worker writes "published" */
    struct markers_drawing published; /* worker writes, DrawFrame task copies */
    struct markers_drawing drawn;     /* DrawFrame task only, as the next one */
    struct markers_entry entries[MARKERS_BOXES + MARKERS_CANON_ENTRIES];
    /* Worker only. Keep the three looks and the boxes off its stack. */
    struct markers_look now, before, used;
    struct markers_box boxes[MARKERS_BOXES];
    uint32_t started; /* the first check of the palettes has run */
    uint32_t requests, wait, any;     /* redraws still to ask for, ticks until the next one, 1 after the first line */
};
extern struct markers_state markers_state;

void markers_draw(struct markers_table *table); /* DrawFrame task, from markers_hook.S at each draw of the layer */
#endif
