/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Only calculation. single_pass_plan.c: from what is wanted to the numbers that the hardware needs, see single_pass_plan.h.
 *
 * Pure arithmetic: an order goes in, struct pass_words comes out. An order that the hardware cannot do is refused here, before anything is touched.
 *
 * All of it follows from sizes and from the two television standards.
 *
 * How the writer goes through the map: it writes 128 lines of one block, jumps to the block beside it, and, for the vectorscope, from the lower
 * row of blocks to the upper one. That follows from the addresses that were written, and the tests walk the same way. */
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_plan.h"

#define BLOCK_LINES 128u
#define BLOCK_BYTES 160u                  /* 128 cells of 10 bits */
#define LAST_CELL (BLOCK_LINES - 1u)      /* a block has as many columns as lines */
#define BOTH_HALVES 0x00010001u           /* the same number in the upper and the lower half of a word */
#define QUARTER_FIRST_MOST 767u           /* 75 % of the height; of a halved picture 766 */

/* How the map of a kind is laid out. Three blocks lie in a line that has room for four: so every map has the same size */
struct pass_raster {
    uint16_t type, line_bytes;
    uint8_t across, down;                 /* blocks */
};
static const struct pass_raster rasters[PASS_KINDS] = {
    [PASS_BRIGHTNESS] = {COUNTER_TYPE_BRIGHTNESS, 4u * BLOCK_BYTES, 4u, 1u},
    [PASS_RGB] = {COUNTER_TYPE_RGB, 4u * BLOCK_BYTES, 3u, 1u},
    [PASS_YPBPR] = {COUNTER_TYPE_YPBPR, 4u * BLOCK_BYTES, 3u, 1u},
    [PASS_VECTORSCOPE] = {COUNTER_TYPE_VECTORSCOPE, 2u * BLOCK_BYTES, 2u, 2u}
};
_Static_assert(4u * BLOCK_BYTES * BLOCK_LINES == PASS_MAP_BYTES && 2u * BLOCK_BYTES * 2u * BLOCK_LINES == PASS_MAP_BYTES, "size of a map");
_Static_assert(PASS_PICTURE_LINE_BYTES == LIVE_PICTURE_WIDTH * LIVE_PICTURE_PIXEL_BYTES, "size of a line of the picture");

static const struct pass_ratio across_1_to_1 = {BOTH_HALVES, SCALER_STEP_ONE, SCALER_FILTER_1_TO_1};
static const struct pass_ratio across_5_to_8 = {8u << 16 | 5u, SCALER_STEP_ONE / 8u, SCALER_FILTER_5_TO_8};

/* The matrices of a television standard follow from the shares of red and blue in the brightness (Kr, Kb), here in ten-thousandths. These are macros and
 * no function, because the camera has no divide instruction: the compiler has to do the arithmetic. */
#define SHARES 10000LL                    /* red + green + blue */
#define ROUNDED(number, divisor) ((2LL * (number) + (divisor)) / (2LL * (divisor)))          /* to the nearest, for numbers above 0 */
#define RGB_ONE 0x1000LL                  /* 1 in the first matrix */
#define RGB_MINUS(factor) (-(factor) & 0x7FFF)
#define LEVEL_ONE 0x400LL                 /* 1 in the second matrix */
#define LEVEL_MINUS(factor) (-(factor) & 0x1FFF)
#define TO_RGB(red, blue) {{                                                                                                                  \
    {RGB_ONE, 0, ROUNDED(2LL * (SHARES - (red)) * RGB_ONE, SHARES)},                                                                            \
    {RGB_ONE, RGB_MINUS(ROUNDED(2LL * (blue) * (SHARES - (blue)) * RGB_ONE, SHARES * (SHARES - (red) - (blue)))),                                \
              RGB_MINUS(ROUNDED(2LL * (red) * (SHARES - (red)) * RGB_ONE, SHARES * (SHARES - (red) - (blue))))},                                 \
    {RGB_ONE, ROUNDED(2LL * (SHARES - (blue)) * RGB_ONE, SHARES), 0}}}
#define TO_LEVELS(red, blue) {{                                                                                                               \
    {ROUNDED((SHARES - (red) - (blue)) * LEVEL_ONE, SHARES), ROUNDED((blue) * LEVEL_ONE, SHARES), ROUNDED((red) * LEVEL_ONE, SHARES)},         \
    {LEVEL_MINUS(ROUNDED((SHARES - (red) - (blue)) * LEVEL_ONE, 2LL * (SHARES - (blue)))), LEVEL_ONE / 2,                                        \
     LEVEL_MINUS(ROUNDED((red) * LEVEL_ONE, 2LL * (SHARES - (blue))))},                                                                         \
    {LEVEL_MINUS(ROUNDED((SHARES - (red) - (blue)) * LEVEL_ONE, 2LL * (SHARES - (red)))),                                                       \
     LEVEL_MINUS(ROUNDED((blue) * LEVEL_ONE, 2LL * (SHARES - (red)))), LEVEL_ONE / 2}}}

static const struct pass_matrix to_rgb_709 = TO_RGB(2126, 722);
static const struct pass_matrix to_rgb_601 = TO_RGB(2990, 1140);
static const struct pass_matrix to_levels_709 = TO_LEVELS(2126, 722);
static const struct pass_matrix to_rgb_brightness = {{{RGB_ONE, 0, 0}, {RGB_ONE, 0, 0}, {RGB_ONE, 0, 0}}};      /* R = G = B = Y: a grey picture */
static const struct pass_matrix to_levels_green = {{{LEVEL_ONE, 0, 0}, {LEVEL_ONE, 0, 0}, {LEVEL_ONE, 0, 0}}};  /* of a grey picture one is enough */
/* The same two for a quarter of the levels: the unit halves the picture before the window and doubles it behind it */
static const struct pass_matrix to_rgb_halved = {{{RGB_ONE / 2, 0, 0}, {RGB_ONE / 2, 0, 0}, {RGB_ONE / 2, 0, 0}}};
static const struct pass_matrix to_levels_doubled = {{{2 * LEVEL_ONE, 0, 0}, {2 * LEVEL_ONE, 0, 0}, {2 * LEVEL_ONE, 0, 0}}};

/* A size in the form of all units */
static uint32_t single_pass_plan_size_pack(uint32_t columns, uint32_t lines)
{
    return (lines - 1u) << 16 | (columns - 1u);
}

/* Is the picture halved in front of the window? Only for the brightness, and only for a quarter of the levels */
static uint32_t single_pass_plan_is_halved(uint32_t kind, uint32_t levels)
{
    return kind == PASS_BRIGHTNESS && levels == PASS_LEVELS_QUARTER;
}

/* Can the unit do these levels? All of them, or a window that ends at the highest level or below it. The vectorscope has no window in the unit, its
 * enlargement is made by the display. Of a halved picture only every second level can be the first */
static int single_pass_plan_has_levels(const struct pass_order *order)
{
    if (order->levels == PASS_LEVELS_ALL)
        return order->first_level == 0u;
    if (order->kind == PASS_VECTORSCOPE)
        return 0;
    if (order->levels == PASS_LEVELS_HALF)
        return order->first_level <= PASS_LEVELS_ALL - PASS_LEVELS_HALF;
    return order->levels == PASS_LEVELS_QUARTER && order->first_level <= QUARTER_FIRST_MOST &&
           !(order->first_level & single_pass_plan_is_halved(order->kind, order->levels));
}

/* Is it a picture that Canon makes, laid below itself as often as the area has room for? */
static int single_pass_plan_has_size(const struct pass_order *order)
{
    int lines = order->lines == LIVE_PICTURE_LINES || order->lines == LIVE_PICTURE_LINES_WIDE;
    int copies = order->copies == 1u || order->copies == 2u || order->copies == 4u;
    return lines && copies && order->columns_256 <= 1u;
}

/* What a window of the brightness changes. limits_in: the four lowest levels count as level 4, of a halved picture that is 2 */
static void single_pass_plan_brightness_window_fill(const struct pass_order *order, struct pass_colours *colours)
{
    /* A level is shifted down by one bit when the picture is halved, and the window goes with it */
    uint32_t halved = single_pass_plan_is_halved(order->kind, order->levels);
    colours->limits_in |= 4u >> halved;
    colours->first_level = (uint32_t)order->first_level >> halved << 16;
    colours->limits_out = (uint32_t)order->levels << 16;
    colours->to_rgb = halved ? &to_rgb_halved : &to_rgb_brightness;
    colours->to_levels = halved ? &to_levels_doubled : &to_levels_green;
}

/* How the counter makes levels. Brightness leaves the colours out in the first matrix, so neither their sign nor their standard matters; its window
 * goes through the levels of the matrices, that of the diagrams side by side through the last word */
static void single_pass_plan_colours_fill(const struct pass_order *order, struct pass_colours *colours)
{
    uint32_t highest = (PASS_LEVELS_ALL - 1u) << 16, brightness = order->kind == PASS_BRIGHTNESS;
    *colours = (struct pass_colours){
        .limits_in = highest, .first_level = 0u, .limits_out = highest, .window = 0u,
        .to_rgb = brightness ? &to_rgb_brightness : &to_rgb_709, .to_levels = &to_levels_709
    };
    if (order->levels == PASS_LEVELS_ALL)
        return;
    colours->window = order->levels == PASS_LEVELS_QUARTER ? COUNTER_WINDOW_QUARTER : COUNTER_WINDOW_HALF;
    if (brightness)
        single_pass_plan_brightness_window_fill(order, colours);
    else
        colours->window |= (uint32_t)order->first_level << 16;
}

/* The way of the writer through the map. A map with two rows of blocks begins with the lower one, so its start lies in the middle */
static void single_pass_plan_writer_fill(const struct pass_raster *raster, uint32_t map, struct pass_words *words)
{
    uint32_t line = raster->line_bytes, rows = raster->down > 1u, halves = rows ? 1u : BOTH_HALVES;
    /* The unit adds these distances to its address by itself. Backwards is 0 - distance: the sum runs over 32 bits and comes out right */
    uint32_t next_line = line - BLOCK_BYTES, next_block = 0u - LAST_CELL * line, back = 0u - BLOCK_BYTES;
    words->writer = (__typeof__(words->writer)){
        .start = map + (rows ? BLOCK_LINES * line : 0u),
        .cells = LAST_CELL * halves, .block_bytes = BLOCK_BYTES * halves, .lines = rows ? LAST_CELL : 0u,
        .blocks = (raster->down - 1u) << 8 | (raster->across - 1u),
        .next_line = {next_line, rows ? line : next_line, next_line},
        .next_block = {rows ? next_block : 0u, next_block, rows ? 0u - 2u * BLOCK_LINES * line : 0u},
        .block_back = {back, rows ? 0u : back, back}, .line_back = 0u - line
    };
}

int single_pass_plan_fill(const struct pass_order *order, uint32_t picture, uint32_t map, struct pass_words *words)
{
    if (order->kind >= PASS_KINDS || !single_pass_plan_has_size(order) || !single_pass_plan_has_levels(order))
        return 0;
    const struct pass_raster *raster = &rasters[order->kind];
    /* The picture has no gap between its lines: two of them are one line of 1280, and 1280 is a width that the scaler can make wider, to 2048 */
    uint32_t wide = order->columns_256, width_in = LIVE_PICTURE_WIDTH << wide, width_out = wide ? width_in / 5u * 8u : width_in;
    uint32_t lines = (uint32_t)order->lines * order->copies >> wide, size_in = single_pass_plan_size_pack(width_in, lines);
    uint32_t size_out = single_pass_plan_size_pack(width_out, lines);
    words->reader = (__typeof__(words->reader)){
        .address = picture, .line_bytes = width_in * LIVE_PICTURE_PIXEL_BYTES, .last_line = lines - 1u,
        .colours = order->kind == PASS_BRIGHTNESS ? READER_COLOURS_OFFSET : READER_COLOURS_SIGNED
    };
    words->port.size = size_in;
    words->cutter = (__typeof__(words->cutter)){.size = size_in, .last_column = width_in - 1u, .last_line = lines - 1u};
    words->scaler = (__typeof__(words->scaler)){
        .size_in = size_in, .size_out = size_out, .last_column = width_out - 1u, .last_line = (lines - 1u) << 16,
        .across = wide ? &across_5_to_8 : &across_1_to_1
    };
    words->counter.size = size_out;
    words->counter.type = raster->type;
    single_pass_plan_colours_fill(order, &words->counter.colours);
    single_pass_plan_writer_fill(raster, map, words);
    return 1;
}

uint32_t single_pass_plan_map_new_bytes_find(uint32_t kind)
{
    /* The square map has two lines of two blocks in 640 bytes, the others one line of three or four */
    return (uint32_t)rasters[kind].across * rasters[kind].down * BLOCK_BYTES;
}

uint16_t single_pass_plan_first_level_calculate(uint32_t kind, uint32_t levels, uint32_t percent)
{
    uint32_t halved = single_pass_plan_is_halved(kind, levels);
    /* The level just below that share of the height; of a halved picture an even one. 0 % is all from the bottom on */
    if (!percent)
        return 0u;
    if (percent > 100u)
        percent = 100u;
    return (uint16_t)((percent * (PASS_LEVELS_ALL >> halved) / 100u - 1u) << halved);
}

void single_pass_plan_canon_colours_fill(struct pass_colours *colours)
{
    static const struct pass_order all_levels = {.kind = PASS_RGB, .levels = PASS_LEVELS_ALL};
    single_pass_plan_colours_fill(&all_levels, colours);
    colours->to_rgb = &to_rgb_601;
}
