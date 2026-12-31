/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Only calculation: no hardware, nothing of Canon's is read or called.
 * What a single pass cannot count (single_pass_map.h): the red trace of a spot, and one line of the picture. The processor counts them in the picture of the
 * pass, with the arithmetic of Canon's unit, so that the marked cells lie where the unit has counted the same pixels. */
#include "scopes.h"
#include "single_pass_map.h"

#define CELLS 512u
#define BLOCK 128u
#define ROWS 128u
#define NOWHERE 255u                      /* no row of the map */
#define LEVELS 1024u
#define SPOT_COLUMNS 64u                  /* room for the marks: more than the spot has columns, 17 of 160 or 27 of 256 */

/* The spot in the small picture: scopes_look.c has it in 2048 columns, 5 / 16 of that */
#define LEFT (SCOPES_SPOT_LEFT * SINGLE_PASS_WIDTH / SCOPES_SPOT_COLUMNS)
#define RIGHT ((SCOPES_SPOT_RIGHT * SINGLE_PASS_WIDTH + SCOPES_SPOT_COLUMNS - 1u) / SCOPES_SPOT_COLUMNS)
/* A part of the lines, as a number of 16 bits behind the point */
#define PART(line) (((line) * 65536u + SCOPES_SPOT_LINES / 2u) / SCOPES_SPOT_LINES)

/* The unit limits each pixel to the window, then takes the first level off, then takes the mean of the pair */
static uint32_t level_in_window(uint32_t level, uint32_t first, uint32_t window)
{
    const uint32_t limited = level < 4u ? 4u : level > first + window ? first + window : level;
    return limited > first ? limited - first : 0u;
}
/* The row of the map for a pair of pixels, 0 the brightest. NOWHERE: above the window; the unit has them in the lowest row, which is not shown then */
static uint32_t row_find(uint32_t y0, uint32_t y1, const struct single_pass_shape *shape)
{
    if (!shape->gain)
        return ROWS - 1u - ((y0 + y1) >> 4);
    const uint32_t window = LEVELS >> shape->gain;
    const uint32_t row = (level_in_window(y0, shape->first, window) + level_in_window(y1, shape->first, window)) >> (4u - shape->gain);
    return row < ROWS ? ROWS - 1u - row : NOWHERE;
}

/* The count 255 is the layer's second colour. All its bits are set, so the block below it stays, and a second mark does no harm */
static void cell_mark(volatile uint32_t *map, uint32_t cell)
{
    const uint32_t bit = cell * 10u + 2u, at = bit >> 5, up = bit & 31u;
    map[at] |= 255u << up;
    if (up > 24u)
        map[at + 1u] |= 255u >> (32u - up);
}

/* Two pixels side by side, as numbers of 10 bits; cb and cr with a sign. In the picture: U Y0 V Y1, a byte each */
struct pair {
    uint32_t y0, y1;
    int32_t cb, cr;
};
static struct pair pair_read(const uint8_t *line, uint32_t number)
{
    const uint8_t *at = line + 4u * number;
    return (struct pair){.y0 = 4u * at[1], .y1 = 4u * at[3], .cb = (int8_t)at[0] * 4, .cr = (int8_t)at[2] * 4};
}
static uint32_t level_read(const uint8_t *line, uint32_t pixel)
{
    return 4u * line[2u * pixel + 1u];
}
/* Pixel i of a line that the scaler has made wider, 5 to 8: it begins 3/16 of a pixel early and rounds. Not for the first and the last pixel */
static uint32_t level_stretched(const uint8_t *line, uint32_t i)
{
    const uint32_t at = 10u * i - 3u, part = at & 15u;
    return (level_read(line, at >> 4) * (16u - part) + level_read(line, (at >> 4) + 1u) * part + 8u) >> 4;
}

static int32_t colour_limit(int32_t v)
{
    return v < 0 ? 0 : v > 1023 ? 1023 : v;
}
/* The cell of a vectorscope: BT.709 to red, green and blue, limited, and back */
static uint32_t vector_cell_find(int32_t y, int32_t cb, int32_t cr)
{
    const int32_t r = colour_limit(y + ((6450 * cr + 2048) >> 12));
    const int32_t g = colour_limit(y + ((-767 * cb - 1917 * cr + 2048) >> 12));
    const int32_t b = colour_limit(y + ((7601 * cb + 2048) >> 12));
    const int32_t to_cb = colour_limit(((-117 * r - 395 * g + 512 * b + 512) >> 10) + 512);
    const int32_t to_cr = colour_limit(((512 * r - 465 * g - 47 * b + 512) >> 10) + 512);
    return (255u - ((uint32_t)to_cr >> 2)) << 8 | (uint32_t)to_cb >> 2;
}

struct pass_lines single_pass_spot_lines_find(uint32_t lines)
{
    const uint32_t top = lines * PART(SCOPES_SPOT_TOP) >> 16, bottom = lines * PART(SCOPES_SPOT_BOTTOM) >> 16;
    return (struct pass_lines){(uint16_t)top, (uint16_t)(bottom - top)};
}

/* A bit for each row and column of the pass, counted from the column of the first pair on. The worker only */
static uint32_t marks[ROWS][SPOT_COLUMNS / 32u];

/* The first pair of the spot and the first one behind it; with 256 columns a line has 1024 pixels when it is counted, 8 / 5 of these */
struct pairs {
    uint32_t begin, end, shift, first; /* shift: pairs in a column of the pass, as a power of two. first: the column of the first pair */
};
static struct pairs pairs_find(const struct single_pass_shape *shape)
{
    const uint32_t wide = shape->layout == SINGLE_PASS_COLUMNS_256, shift = shape->kind != PASS_VECTORSCOPE;
    const uint32_t begin = wide ? (4u * LEFT + 4u) / 5u : (LEFT + 1u) / 2u, end = wide ? (4u * RIGHT + 4u) / 5u : (RIGHT + 1u) / 2u;
    return (struct pairs){begin, end, shift, begin >> shift};
}

void single_pass_spot_begin(void)
{
    for (uint32_t i = 0u; i < ROWS; ++i)
        for (uint32_t j = 0u; j < SPOT_COLUMNS / 32u; ++j)
            ((volatile uint32_t *)marks[i])[j] = 0u; /* volatile: the image has no memset */
}

void single_pass_spot_lines_take(volatile uint32_t *map, const uint8_t *from, uint32_t lines, const struct single_pass_shape *shape)
{
    const struct pairs pairs = pairs_find(shape);
    for (; lines; --lines, from += PASS_PICTURE_LINE_BYTES)
        for (uint32_t n = pairs.begin; n < pairs.end; ++n) {
            if (shape->kind == PASS_VECTORSCOPE) { /* of a pair it takes the second brightness alone */
                const struct pair two = pair_read(from, n);
                cell_mark(map, vector_cell_find((int32_t)two.y1, two.cb, two.cr));
                continue;
            }
            const uint32_t wide = shape->layout == SINGLE_PASS_COLUMNS_256, at = (n >> pairs.shift) - pairs.first;
            const uint32_t y0 = wide ? level_stretched(from, 2u * n) : level_read(from, 2u * n);
            const uint32_t y1 = wide ? level_stretched(from, 2u * n + 1u) : level_read(from, 2u * n + 1u);
            const uint32_t row = row_find(y0, y1, shape);
            if (row != NOWHERE)
                marks[row][at >> 5] |= 1u << (at & 31u);
        }
}

/* The column of the pass that cell x of a line shows, as cell_count() in single_pass_map.c */
static uint32_t column_find(uint32_t x, uint32_t layout)
{
    const uint32_t block = x / BLOCK, c = x % BLOCK;
    return layout == SINGLE_PASS_COLUMNS_256 ? block * 64u + (c >> 1) : block * 40u + (c * 5u >> 4);
}

void single_pass_spot_end(volatile uint32_t *map, const struct single_pass_shape *shape)
{
    if (shape->kind == PASS_VECTORSCOPE)
        return;
    const uint32_t first = pairs_find(shape).first;
    for (uint32_t x = 0u; x < CELLS; ++x) {
        const uint32_t at = column_find(x, shape->layout) - first;
        if (at >= SPOT_COLUMNS)
            continue;
        for (uint32_t row = 0u; row < ROWS; ++row)
            if (marks[row][at >> 5] >> (at & 31u) & 1u)
                cell_mark(map, row * CELLS + x);
    }
}

void single_pass_line_write(volatile uint32_t *map, const uint8_t *from, const struct single_pass_shape *shape)
{
    static uint8_t a[CELLS], b[CELLS];    /* the worker only: too large for its stack. The rows of the one or two pixels of a column */
    uint32_t word = 0u, bits = 0u;
    for (uint32_t x = 0u; x < CELLS; ++x) {
        const uint32_t pixel = (x * SINGLE_PASS_WIDTH + CELLS - 1u) / CELLS, next = ((x + 1u) * SINGLE_PASS_WIDTH + CELLS - 1u) / CELLS;
        const uint32_t y0 = level_read(from, pixel), y1 = next - pixel > 1u ? level_read(from, pixel + 1u) : y0;
        a[x] = (uint8_t)row_find(y0, y0, shape);
        b[x] = (uint8_t)row_find(y1, y1, shape);
    }
    for (uint32_t row = 0u; row < ROWS; ++row)
        for (uint32_t x = 0u; x < CELLS; ++x) {
            const uint32_t v = ((a[x] == row) + (b[x] == row)) * (SINGLE_PASS_COUNT_MOST / 2u) << 2 | x / BLOCK;
            word |= v << bits;
            bits += 10u;
            if (bits >= 32u) {
                *map++ = word;
                bits -= 32u;
                word = v >> (10u - bits);
            }
        }
}
