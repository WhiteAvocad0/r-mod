/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_plan.h: from what is wanted to the numbers that the hardware needs. Pure arithmetic, any task, no hardware.
 *
 * Words: a "pass" is one count of one live picture. The "map" is its result, 81,920 bytes: how many pixels of each level stand in each column. It is
 * written in "blocks" of 128 columns. A "window" of levels: only half or a quarter of the levels, spread over the whole height of the map. */
#ifndef SINGLE_PASS_PLAN_H
#define SINGLE_PASS_PLAN_H
#include <stdint.h>

#define PASS_LEVELS_ALL 1024u
#define PASS_LEVELS_HALF 512u
#define PASS_LEVELS_QUARTER 256u          /* four times enlarged, the smallest window that the unit has */
#define PASS_MAP_BYTES 81920u             /* the same for every kind of diagram */
#define PASS_PICTURE_LINE_BYTES 1280u     /* 640 pixels of 2 bytes, without a gap to the next line */

enum pass_kind { PASS_BRIGHTNESS, PASS_RGB, PASS_YPBPR, PASS_VECTORSCOPE, PASS_KINDS };

/* What is wanted. The caller fills it, nobody changes it during the count */
struct pass_order {
    uint16_t lines;                       /* of the live picture: 360, or 338 in the modes 17:9 */
    uint16_t copies;                      /* 1, 2 or 4 times below each other: a small picture gives small counts */
    uint8_t columns_256;                  /* 0: the diagram is 160 columns wide. 1: 256, for this two lines are read as one and widened */
    uint8_t kind;                         /* enum pass_kind */
    uint16_t first_level, levels;         /* 0 and PASS_LEVELS_ALL, or a window: its lowest level, and PASS_LEVELS_HALF or
                                           * PASS_LEVELS_QUARTER. The vectorscope has none */
};

/* Whole lines of the counted picture that the caller wants to see too. number 0: none */
struct pass_lines {
    uint16_t first, number;
};

/* How the scaler makes the output wider: out / in, and what its filter needs for it */
struct pass_ratio {
    uint32_t ratio, step, filter[4];
};

/* Three results from three colours each: factor[result][colour], negative ones cut to the bits that the unit has */
struct pass_matrix {
    uint16_t factor[3][3];
};

/* How the counter makes a level out of a pixel */
struct pass_colours {
    uint32_t limits_in, first_level, limits_out, window;
    const struct pass_matrix *to_rgb;     /* rows R, G, B; colours Y, Cb, Cr */
    const struct pass_matrix *to_levels;  /* rows Y, Cb, Cr; colours G, B, R */
};

/* Everything that depends on the order, ready for the registers, by unit. A size is (lines - 1) << 16 | (columns - 1). What is the same for every order
 * has no field: its value stands beside the register in single_pass_canon.h */
struct pass_words {
    struct { uint32_t address, line_bytes, last_line, colours; } reader;      /* colours: what Canon's service takes, not the value of the register */
    struct { uint32_t size; } port;
    struct { uint32_t size, last_column, last_line; } cutter;
    struct { uint32_t size_in, size_out, last_column, last_line; const struct pass_ratio *across; } scaler;      /* last_line: in the upper half */
    struct { uint32_t size, type; struct pass_colours colours; } counter;
    struct {
        uint32_t start;                   /* address of the first block, for the vectorscope the middle of the map */
        uint32_t cells, block_bytes, lines, blocks;
        uint32_t next_line[3];            /* from the end of a block's line to its next line */
        uint32_t next_block[3];           /* from the end of a block: not used, to the next one beside it, to the next row of blocks */
        uint32_t block_back[3], line_back;                                    /* negative widths of a block and of a line */
    } writer;
};

/** @brief Calculates all numbers for one count, so that nothing is left to think about while the hardware is held.
 *  @param picture where the copies of the live picture begin, @param map where the map begins: both the low half of the address in window 3
 *  @return 1: the words are complete. 0: the hardware cannot do what the order asks for, the words are untouched */
int single_pass_plan_fill(const struct pass_order *order, uint32_t picture, uint32_t map, struct pass_words *words);

/** @brief How much of a map of this kind the unit writes. Three colours side by side leave the last quarter of each line as it was.
 *  @param kind below PASS_KINDS. @return bytes at the begin of each 640 bytes of the map: 640 or 480 */
uint32_t single_pass_plan_map_new_bytes_find(uint32_t kind);

/** @brief The lowest level of a window whose lower edge is set in per cent of the height (0, 15, 30, 45, 50, for a quarter also 60 and 75).
 *  @param kind of the diagram, @param levels size of the window: the unit halves the brightness for a quarter, so there only even levels are possible.
 *  @return the level for pass_order.first_level. Above 50 % for a half and above 75 % for a quarter the order is refused, because the window would end
 *  above the highest level */
uint16_t single_pass_plan_first_level_calculate(uint32_t kind, uint32_t levels, uint32_t percent);

/** @brief The state in which Canon leaves the counter after its own opening: all levels, colours of BT.601. It is put back after a count; nothing of
 *  Canon's is known to read it, so this is a courtesy. */
void single_pass_plan_canon_colours_fill(struct pass_colours *colours);
#endif
