/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Opt-in --scopes (scopes.h): which words Canon's waveform unit and its display layer get. Numbers only: nothing is read here and
 * no function of Canon's is called. */
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* The three diagrams. The unit counts into a map of cells in memory; the layer shows the cells of this map. */
static const struct diagram {
    uint32_t kind;           /* Canon's number of the diagram */
    uint32_t memory_columns; /* cells from one line of the map to the next, the same for the unit and the layer */
    uint32_t columns, lines; /* cells that are shown */
    uint32_t enlarge;        /* of the layer: 1 shows each line of the map in two lines of the screen */
} diagrams[] DATA = {
    /* the width of the picture, the brightness from below to above */
    [SCOPES_WAVEFORM - 1u] = {0u, 512u, 512u, 128u, 1u},
    /* the same three times: how much red, green and blue, side by side. The last quarter of each line stays empty */
    [SCOPES_PARADE - 1u] = {4u, 512u, 384u, 128u, 1u},
    /* the colours: which one by the direction, how strong by the distance from the middle */
    [SCOPES_VECTORSCOPE - 1u] = {8u, 256u, 256u, 256u, 0u},
};
_Static_assert(512u * 128u * 10u <= SCOPES_MAP_BYTES * 8u && 256u * 256u * 10u <= SCOPES_MAP_BYTES * 8u, /* 10 bits a cell */
               "a map has room for each diagram");

/* The rear screen has 1024 x 682 points. The live picture, 1024 x 576, begins in line 53. The diagram stands at its right, 124
 * points from the edge, beside Canon's symbols (card, white balance, Picture Style), and in the middle of its height. */
#define SCREEN_WIDTH 1024u
#define PICTURE_TOP 53u
#define PICTURE_LINES 576u
#define FREE_AT_RIGHT 124u

#define FULL 255u
#define LINES 176u /* gray, so that the lines are weaker than the trace */
#define BACKGROUND_OPACITY 153u /* 60 %: behind the diagram the picture is darker, but there */

/* Y, Cb, Cr to red, green and blue by ITU-R BT.709. 0x1000 is 1; a negative factor is 0x8000 less its amount. In front of the
 * factors: no offset, and the whole range of 10 bits. */
const uint32_t scopes_matrix[13] DATA = {
    0u,      0u,      0x3FFu,  0u,
    0x1000u, 0u,      0x1932u, /* red = Y + 1.5748 Cr */
    0x1000u, 0x7D01u, 0x7883u, /* green = Y - 0.1873 Cb - 0.4681 Cr */
    0x1000u, 0x1DB1u, 0u,      /* blue = Y + 1.8556 Cb */
};

/* One colour of the layer: red, green, blue and how much of the picture it hides */
CODE static uint32_t *colour(uint32_t *to, uint32_t red, uint32_t green, uint32_t blue, uint32_t opacity)
{
    to[0] = red;
    to[1] = green;
    to[2] = blue;
    to[3] = opacity;
    return to + 4;
}

CODE uint32_t scopes_plan_make(uint32_t scope, uint32_t width, uint32_t height, struct scopes_plan *plan)
{
    if (scope - SCOPES_WAVEFORM >= sizeof diagrams / sizeof *diagrams)
        return 0u;
    const struct diagram *d = &diagrams[scope - SCOPES_WAVEFORM];
    /* The live picture of a movie has one of these two sizes. With another one the unit would have to scale, and with a size that
     * it cannot scale Canon's function stops the camera. */
    if (!(width == 2048u && height == 1080u) && !(width == 4096u && height == 2160u))
        return 0u;
    uint32_t *a = plan->area, *l = plan->layer;
    a[0] = a[1] = 0u;
    a[2] = a[4] = width; /* goes in, and is counted, at the same size */
    a[3] = a[5] = height;
    a[6] = d->kind;
    a[7] = d->memory_columns;

    /* The display, then six colours: background, the cells that hold 255 (scopes_lines.c), and one for each quarter of a line of the map */
    uint32_t *c = plan->colour;
    *c++ = 0u;
    c = colour(c, 0u, 0u, 0u, BACKGROUND_OPACITY);
    c = colour(c, LINES, LINES, LINES, FULL);
    for (uint32_t i = 0u; i < 4u; ++i) /* green, but the parade has red, green, blue, and its fourth quarter is empty */
        c = scope != SCOPES_PARADE || i & 1u ? colour(c, 0u, FULL, 0u, FULL) : colour(c, i ? 0u : FULL, 0u, i ? FULL : 0u, FULL);

    l[0] = 0u; /* the rear screen */
    l[1] = l[SCOPES_LAYER_LOW] = l[SCOPES_LAYER_HIGH] = 0u;
    l[4] = d->memory_columns; /* in memory: has to be what the unit writes, or the diagram is torn into slanted lines */
    l[5] = d->lines;
    l[6] = l[7] = 0u; /* the first cell that is shown */
    l[8] = SCREEN_WIDTH - FREE_AT_RIGHT - d->columns;
    l[9] = PICTURE_TOP + (PICTURE_LINES - (d->lines << d->enlarge)) / 2u;
    l[10] = d->columns; /* and how many */
    l[11] = d->lines;
    l[12] = d->enlarge;
    l[13] = 0u;
    return 1u;
}
