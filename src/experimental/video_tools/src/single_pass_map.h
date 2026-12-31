/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_map.h: from what a single pass has counted to a map that looks like one of Canon's waveform unit. Only calculation.
 *
 * A pass counts Canon's small live picture, 640 x 360 or 640 x 338 pixels, so its map has fewer columns in use and smaller counts than the map of a
 * large picture. The form is the same: 512 x 128 cells, for the vectorscope 256 x 256; each cell has 10 bits, two with the number of its block and
 * eight with the count. single_pass_map.c spreads the columns and enlarges the counts, so that the layer of the display shows both in the same way.
 *
 * Two things a pass cannot count by itself: the red trace of a spot, and one line of the picture. single_pass_marks.c counts them with the processor, in
 * the same picture that the pass has counted, with the arithmetic of the unit. */
#ifndef SINGLE_PASS_MAP_H
#define SINGLE_PASS_MAP_H
#include <stdint.h>
#include "single_pass_plan.h"

#define SINGLE_PASS_ROW_BYTES 640u        /* 512 cells: one line of a waveform, two of a vectorscope */
#define SINGLE_PASS_WIDTH 640u            /* pixels of a line of the small live picture */
#define SINGLE_PASS_COUNT_MOST 254u       /* where the unit stops counting; 255 is another colour of the layer */

/* How the columns of a pass lie in its map */
enum single_pass_layout {
    SINGLE_PASS_ONE_COPY,                 /* 160 columns, the picture is counted once; the only one for the vectorscope */
    SINGLE_PASS_COLUMNS_256,              /* the picture four times below each other; even lines in columns 0 to 255, odd ones in 256 to 511. Of a parade
                                           * 0 to 63 and 64 to 127 of each block */
    SINGLE_PASS_FOUR_COPIES               /* 160 columns, four times: twice as many cells to be seen as from one copy, because the unit shows no cell with
                                           * fewer than 16 samples */
};

/* What was ordered */
struct single_pass_shape {
    uint32_t kind;                        /* enum pass_kind */
    uint32_t layout;                      /* enum single_pass_layout */
    uint32_t lines;                       /* of the picture */
    uint32_t gain, first;                 /* 0: all levels, 1: half of them, 2: a quarter; from this level on */
};

/** @brief Whole rows of the map of a pass into the same rows of a map for the layer. @param map its word 0, @param at first byte in the map of the pass, a
 *  multiple of SINGLE_PASS_ROW_BYTES, @param raw the bytes from there on, @param bytes whole rows; a rest is left out */
void single_pass_map_rows_write(volatile uint32_t *map, uint32_t at, const uint8_t *raw, uint32_t bytes, const struct single_pass_shape *shape);

/** @brief The lines of the picture that belong to the spot: the same part that scopes_marks.c frames in the live picture */
struct pass_lines single_pass_spot_lines_find(uint32_t lines);
/** @brief Three steps for the spot, after all rows of the map: begin, whole lines of the picture in any number of calls, end. The end marks the cells of a
 *  waveform; those of a vectorscope are marked at once. A marked cell has the count 255 */
void single_pass_spot_begin(void);
void single_pass_spot_lines_take(volatile uint32_t *map, const uint8_t *from, uint32_t lines, const struct single_pass_shape *shape);
void single_pass_spot_end(volatile uint32_t *map, const struct single_pass_shape *shape);

/** @brief The whole map of one line of the picture: each column shows the one or two pixels that begin in it */
void single_pass_line_write(volatile uint32_t *map, const uint8_t *from, const struct single_pass_shape *shape);
#endif
