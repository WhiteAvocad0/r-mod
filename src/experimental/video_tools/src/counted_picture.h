/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_COUNTED_PICTURE_H
#define R5_COUNTED_PICTURE_H
#include <stdint.h>
#include "picture_lines_canon.h"
/* Declarations; only picture_lines_driver.c works on the hardware.
 * Diagrams for which the processor looks at the picture itself, point by point (counted.h): the CIE diagram, and each diagram in playback. Canon's
 * pictures lie in a memory that the processor cannot read, so Canon's copy unit brings one line after the other. That and the counting take long, so it
 * is done in portions, a few milliseconds of each tick, and once for each diagram, not for each picture.
 *
 *   live_picture.c          which live picture there is, and how its colours are coded
 *   playback_picture.c      the same for the image in playback
 *   picture_lines_driver.c  brings a line of it, by Canon's copy unit
 *   counted_cie.c           which cell of the CIE diagram a point belongs to, and the lines of that diagram
 *   counted_unit.c          waveform, parade and vectorscope, counted as the waveform unit does it over the live picture
 *   counted_histogram.c     the histogram of the image in playback
 *   counted_measure.c       the portions, from the empty counts to the finished map */

/* A picture in Canon's memory: 10 bits, two points in 5 bytes: Cb, Y, Cr, Y */
struct counted_picture {
    uint32_t low, high;            /* where its first line begins. The live picture has another place each time */
    uint32_t pitch;                /* bytes from line to line */
    uint32_t x, y, width, height;  /* the part without black bars, in points; x and width are multiples of 8 */
    uint32_t matrix, range, curve; /* Canon's numbers for the coding of its colours: enum below */
    uint32_t image;                /* in playback Canon's number of the image; 0: the live picture */
    uint32_t guessed;              /* 1: x, y, width and height of the live picture come from the number of its points alone */
};
enum { PICTURE_709, PICTURE_601, PICTURE_2020, PICTURE_CINEMA_GAMUT, PICTURE_MATRICES };
enum { PICTURE_0_255, PICTURE_16_254, PICTURE_16_235, PICTURE_0_1023, PICTURE_64_1019, PICTURE_64_940, PICTURE_RANGES };
enum { PICTURE_SRGB, PICTURE_ADOBE_RGB, PICTURE_CANON_LOG, PICTURE_PQ, PICTURE_HLG, PICTURE_CANON_LOG_3, PICTURE_CURVES };

/* The high word of a place: which part of Canon's memory it is in. Canon lets parts 4 and 5 sleep as soon as nothing of its own lies in them, and a copy
 * from a part that sleeps, or that there is not, stops the camera. Parts 1 to 3 never sleep. All pictures seen so far were in part 3 */
#define PICTURE_HIGH_FIRST 1u
#define PICTURE_HIGH_LAST 3u
static inline uint32_t picture_high_ok(uint32_t high)
{
    return high >= PICTURE_HIGH_FIRST && high <= PICTURE_HIGH_LAST;
}

/* ---- the live picture (live_picture.c) ---- */
/* The copy that Canon makes of each picture for its own histogram, 1024 points wide on the rear screen, 1600 or 1408 in the viewfinder. 1; 0: there is
 * none, as in photo mode, or its words do not fit together now */
uint32_t live_picture(uint32_t finder, struct counted_picture *picture);

/* ---- the image in playback (playback_picture.c), --playback-scopes ---- */
/* SCOPES_VISIBLE, and SCOPES_ON_FINDER: playback shows one image that stands, nothing of Canon's lies over it, and this display has a diagram. Else 0 */
uint32_t playback_view(void);
uint32_t playback_picture(uint32_t finder, struct counted_picture *picture); /* as live_picture(). 0 also while Canon goes on to another image */

/* ---- its lines (picture_lines_driver.c) ---- */
#define PICTURE_LINE_BYTES 4000u /* the longest line, 1600 points */
struct picture_lines_state { /* worker */
    uint32_t line[(PICTURE_LINE_BYTES + 32u) / 4u] __attribute__((aligned(32))); /* one line; the copy unit needs multiples of 32 */
    int32_t fault; /* Canon's last answer that was no 0, for the log */
};
extern struct picture_lines_state picture_lines_state;
uint32_t picture_lines_ready(void); /* 1: Canon has set up the channel */
/* The points of this line of the part, 0 to height - 1; 0: Canon has refused. Until the next call */
const uint8_t *picture_lines_copy(const struct counted_picture *picture, uint32_t line);

/* ---- the counts ---- */
/* 256 lines of 256 cells, or 128 of 512, in two halves: a number of 16 bits for each cell. The highest bit: this cell has the colour of the lines */
#define COUNTS_HALF 0x8000u /* cells */
#define COUNTS_LINE 0x8000u /* bit */
#define COUNTS_MOST 0x7FFEu
/* One more pair of points in this cell */
static inline __attribute__((always_inline)) void counts_add(volatile uint16_t *const half[2], uint32_t cell)
{
    volatile uint16_t *const at = &half[cell / COUNTS_HALF][cell % COUNTS_HALF];
    const uint32_t count = *at;
    if (count < COUNTS_MOST)
        *at = (uint16_t)(count + 2u);
}
/* The codes of two points that stand side by side, 10 bits each. They have their colour in common */
struct counted_pair { uint32_t y[2], cb, cr; };
static inline __attribute__((always_inline)) void counted_pair_read(struct counted_pair *pair, const uint8_t *p)
{
    pair->cb = p[0] | (p[1] & 3u) << 8;
    pair->y[0] = p[1] >> 2 | (p[2] & 15u) << 6;
    pair->cr = p[2] >> 4 | (p[3] & 63u) << 4;
    pair->y[1] = p[3] >> 6 | (uint32_t)p[4] << 2;
}
/* number / by, rounded down, for a result below 2^bits. This processor has no divide instruction */
static inline uint32_t counted_quotient(uint32_t number, uint32_t by, uint32_t bits)
{
    uint32_t result = 0u;
    while (bits--)
        if (number >> bits >= by) {
            number -= by << bits;
            result |= 1u << bits;
        }
    return result;
}
/* The waveform unit gives a cell a light of 1 for each 16 points of a picture with 2048 x 1080. So a thousandth or two of the picture in one cell is its
 * full light, 254, also in a picture that has fewer points */
#define UNIT_POINTS (2048u * 1080u / 16u)

/* ---- the CIE diagram (counted_cie.c), --cie-diagram ---- */
struct counted_cie_state { /* worker */
    const uint32_t *light;  /* the light of every eighth code, by the curve */
    const int16_t *xyz;     /* from red, green and blue to X, Y and X + Y + Z */
    const int16_t *colours; /* from Cb and Cr to red, green and blue */
    int32_t black, gain;    /* the code of black, and the factor of Y */
    uint32_t dark;          /* less light than this in red, green and blue: no colour can be told */
    uint32_t factor;        /* from a count to the light of its cell */
};
extern struct counted_cie_state counted_cie_state;
/* For so many points of a picture that is coded like this one. 1; 0: HLG, or a coding that is not known */
uint32_t counted_cie_begin(const struct counted_picture *picture, uint32_t points);
void counted_cie_plan(uint32_t finder); /* scopes_state.plan for the window of the vectorscope */
uint32_t counted_cie_cell(uint32_t y, uint32_t cb, uint32_t cr); /* the cell of a colour in 10 bits, or COUNTED_NO_CELL: too dark, or outside */
#define COUNTED_NO_CELL 0xFFFFFFFFu
void counted_cie_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const half[2]); /* counts the points of a line */
void counted_cie_lines(volatile uint16_t *const half[2]); /* the colours of the rainbow, and BT.709 and BT.2020, where no point was counted */
void counted_cie_row(uint32_t row, volatile uint16_t *const half[2], volatile uint32_t *map); /* COUNTED_WORDS of the map, row 0 to 127 */

/* ---- as the waveform unit counts (counted_unit.c), --playback-scopes ---- */
struct counted_unit_state { /* worker */
    uint32_t kind, ypbpr;              /* SCOPES_WAVEFORM ...; the parade: 1: Y, Pb and Pr */
    uint32_t gain, first;              /* 0 all levels fill the height, 1 half, 2 a quarter of them; from this level on */
    uint32_t old;                      /* 1: the colours are coded by BT.601, as in photos */
    uint32_t columns, step;            /* that are counted; and from one pair of points to the next, 65536 is one column */
    uint32_t factor;                   /* from a count to the light of its cell */
    uint32_t signal;                   /* enum scopes_signal, for the lines */
};
extern struct counted_unit_state counted_unit_state;
void counted_unit_plan(uint32_t finder); /* scopes_state.plan and .scope for the diagram that is chosen, with its size and place */
void counted_unit_begin(const struct counted_picture *picture, uint32_t points); /* so many of its points will be counted */
void counted_unit_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const half[2]); /* of a line of the picture */
void counted_unit_row(uint32_t row, volatile uint16_t *const half[2], volatile uint32_t *map); /* COUNTED_WORDS of the map */
void counted_unit_finish(volatile uint32_t *map); /* after the last row: Attack, and the lines and letters */
void counted_unit_rgb(const struct counted_pair *pair, uint32_t old, uint32_t rgb[2][3]); /* red, green and blue of both points, 0 to 1023 */

/* ---- the histogram of an image (counted_histogram.c), --playback-scopes with --histogram ---- */
void counted_histogram_points(const uint8_t *points, uint32_t pairs, uint32_t old, volatile uint16_t *const half[2]);
void counted_histogram_bars(uint32_t rgb, uint32_t points, volatile uint16_t *const half[2]); /* so many points were counted: the bars from them */

/* ---- the portions (counted_measure.c) ---- */
struct counted_measure_state { /* worker */
    uint32_t phase;                 /* enum in counted_measure.c */
    uint32_t at, step;              /* the next portion of this phase; every so many lines of the picture are counted */
    uint32_t looks;                 /* in this tick that did not find the picture of the measurement */
    uint32_t other, waited;         /* ticks in which only "next" was there instead of it; ticks with others only, or without one that stays */
    uint32_t way;                   /* 1: Canon's words for the part of the live picture were there once: no guess counts any more */
    uint32_t map;                   /* the number of the map that gets the diagram */
    uint32_t choice;                /* what is counted: the kind of diagram, COUNTED_DETAIL, COUNTED_PLAYBACK (counted.h) */
    uint32_t points;                /* how many are counted in all */
    struct counted_picture picture; /* the one that is counted; the live picture has a new place each time */
    struct counted_picture next;    /* the last other one */
};
extern struct counted_measure_state counted_measure_state;
void counted_measure_reset(void); /* the next step begins a measurement */
void counted_measure_again(void); /* the same, but only when the last one has ended: a button that is pressed twice changes nothing */
enum counted_says { COUNTED_RESTS, COUNTED_WORKS, COUNTED_STANDS }; /* no picture was accepted yet; one is counted; the last measurement is complete */
uint32_t counted_measure_says(void); /* for the words on the button of the CIE diagram */
/* Worker, every tick. "choice" as in counted_state; "shown": the map on the screen, SCOPES_MAPS for none; it is not written. enum counted_why.
 * COUNTED_READY: .map is complete. COUNTED_OTHER, in playback: the finished diagram belongs to an image that is not there any more */
uint32_t counted_measure_step(uint32_t choice, uint32_t shown);
#endif
