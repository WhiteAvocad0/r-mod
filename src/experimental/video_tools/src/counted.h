/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_COUNTED_H
#define R5_COUNTED_H
#include <stdint.h>
#include "counted_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Diagrams that the processor makes, because Canon's waveform unit does not know them. They are chosen like the others in the row "WFM Function" of
 * R Mod's page, so each of them needs --video-menu, and they stand in the same windows: Size, Position and a finger move them too.
 *
 *   Histogram (--histogram)       how many points of the picture have each brightness, or each level of red, green and blue
 *   CIE Diagram (--cie-diagram)   which colours the picture has, in the CIE 1931 chart. One measurement at a time, and then it stands
 *   in playback (--playback-scopes)   the diagram that is chosen, also waveform, parade and vectorscope, over a photo or a clip that stands: Canon
 *                                 has the waveform unit closed there. It is counted once for each image
 *
 *   counted.c             which of them belongs on the screen, and when it may have the maps and the layer of the waveform unit
 *   counted_histogram.c   the numbers that Canon counts for its own histogram, and the lines of the diagram from them
 *   counted_measure.c     the CIE diagram, and all in playback, from the points of the picture to the map (counted_picture.h)
 *
 * The unit and the processor never work at the same time. While such a diagram is chosen the unit is open but gets no map, as with "Off". It has the
 * maps back as soon as another diagram is chosen. The processor works in portions, a part of a map in each tick of the worker, so keys and live
 * picture do not wait for it.
 *
 * Nothing of Canon's is changed. */

/* ---- which, and when (counted.c) ---- */
enum counted_kind { COUNTED_NONE, COUNTED_HISTOGRAM, COUNTED_CIE, COUNTED_OF_UNIT /* waveform, parade, vectorscope: in playback */ };
/* What the display in use should show: the kind, SCOPES_ON_FINDER, and */
#define COUNTED_KIND 3u
#define COUNTED_DETAIL 8u /* the histogram in red, green and blue; the CIE diagram with its lines */
#define COUNTED_PLAYBACK 16u
#define COUNTED_CHANGES_AT 5u /* the first bit of the number of changes of the settings */
/* Why there is no diagram, or no new one. The next tick asks again, for as long as the camera runs */
enum counted_why {
    COUNTED_FINE,
    COUNTED_BUSY,       /* the waveform unit still writes into the maps */
    COUNTED_NO_RIGHT,   /* this display may not read the memory of the maps */
    COUNTED_NO_NUMBERS, /* Canon has no count of the picture, or not a whole one */
    COUNTED_OLD,        /* and it does not count any more */
    COUNTED_NO_LAYER,   /* Canon has refused the layer; the next try comes after a pause */
    COUNTED_NO_PICTURE, /* there is no copy of the live picture or no image, or its words do not fit together */
    COUNTED_CODING,     /* its colours are coded in a way that is not known here, as with HLG */
    COUNTED_NO_COPY,    /* Canon's copy unit is not ready or has refused; the next try comes after a pause */
    COUNTED_READY,      /* no reason: a new map is complete */
    COUNTED_OTHER       /* no reason: there is another picture than the one of the diagram */
};
struct counted_state { /* worker */
    uint32_t kind;   /* enum counted_kind: it has the maps and the layer now. 0: scopes.c may have them */
    uint32_t choice; /* with which display and settings it began: another choice, and it begins anew */
    uint32_t row;    /* the next line of the map at work */
    uint32_t map;    /* the number of this map */
    uint32_t quiet, stopped; /* ticks since the waveform unit was stopped; the number of the live picture then */
    uint32_t misses; /* ticks in a row without new numbers */
    uint32_t pause;  /* ticks until the next try after a refusal, */
    uint32_t refused; /* and which one */
    uint32_t look, place; /* of a diagram that stands: the settings, and where a finger has moved it, as the layer has them */
    uint32_t said;   /* the last row in the log: kind and reason */
};
extern struct counted_state counted_state;

/* ---- a line of a map ---- */
#define COUNTED_ROWS 128u  /* lines of the map */
#define COUNTED_WORDS 160u /* of a line: 512 cells of 10 bits, or two lines of 256 */
struct counted_cells {
    volatile uint32_t *to; /* the next word */
    uint32_t bits, have;   /* cells that do not fill a word yet, and how many bits they have */
};
/* The next cell: its light above two bits with the number of its quarter */
static inline __attribute__((always_inline)) void counted_put(struct counted_cells *cells, uint32_t cell)
{
    cells->bits |= cell << cells->have;
    cells->have += 10u;
    if (cells->have < 32u)
        return;
    *cells->to++ = cells->bits;
    cells->have -= 32u;
    cells->bits = cell >> (10u - cells->have);
}

/* ---- the histogram (counted_histogram.c) ---- */
struct counted_histogram_state { /* worker */
    uint32_t table, sum; /* the numbers of the last diagram: where Canon had them, and a sum over them */
    uint32_t last;       /* the last column that is shown */
    uint8_t bar[512];    /* how high each column is, 0 to COUNTED_ROWS */
};
extern struct counted_histogram_state counted_histogram_state;
uint32_t counted_histogram_rgb(void);                          /* 1: Canon's setting [Histogram disp] says RGB; 0: brightness */
void counted_histogram_plan(uint32_t rgb, uint32_t finder);    /* its words for the layer, in scopes_state.plan */
uint32_t counted_histogram_take(uint32_t rgb);                 /* enum counted_why. COUNTED_FINE: .bar has new numbers */
void counted_histogram_line(uint32_t row, uint32_t scale, volatile uint32_t *line); /* scale 1: with the lines at each quarter */
#endif
