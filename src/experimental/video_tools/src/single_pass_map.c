/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The map of a single pass as a map of Canon's unit (single_pass_map.h): more cells for each column, and counts as if all pixels of the large picture were
 * counted. The unit writes count / 16, rounded down. In Full HD a full column of it has 2048 / 512 x 1080 = 4320 samples. */
#include "single_pass_map.h"

_Static_assert(PASS_MAP_BYTES % SINGLE_PASS_ROW_BYTES == 0u, "a map ends with a whole row, so its last piece does too");
#define CELLS 512u
#define BLOCK 128u                        /* cells with the same block number */
#define WAVE_TIMES 3u                     /* 4320 samples of the unit, 4 x 360 of a pass with 160 columns */
#define VECTOR_EIGHTHS 77u                /* 2048 x 1080 of the unit, 640 x 360 of a pass: 9.6 */

/* At most where Canon's unit stops: 255 is the second colour of the layer */
static uint32_t count_limit(uint32_t count)
{
    return count < SINGLE_PASS_COUNT_MOST ? count : SINGLE_PASS_COUNT_MOST;
}

/* Four cells of 10 bits in five bytes: the upper eight bits of each are its count */
static void row_unpack(const uint8_t *raw, uint8_t *out)
{
    for (uint32_t k = CELLS / 4u; k; --k, raw += 5, out += 4) {
        out[0] = (uint8_t)(raw[0] >> 2 | (raw[1] & 3u) << 6);
        out[1] = (uint8_t)(raw[1] >> 4 | (raw[2] & 15u) << 4);
        out[2] = (uint8_t)(raw[2] >> 6 | (raw[3] & 63u) << 2);
        out[3] = raw[4];
    }
}

/* The count of one cell. A parade has a part in each of the first three blocks, the brightness one picture over all four */
static uint32_t cell_count(const uint8_t *row, uint32_t x, const struct single_pass_shape *shape)
{
    const uint32_t block = x / BLOCK, c = x % BLOCK, parts = shape->kind == PASS_RGB || shape->kind == PASS_YPBPR;
    if (shape->kind == PASS_VECTORSCOPE)
        return count_limit(row[x] * VECTOR_EIGHTHS >> 3);
    if (parts && block == 3u)
        return 0u;                        /* the unit writes nothing there */
    /* 40 or 64 columns of the pass become the 128 cells of a block: c * 5 / 16 = c * 40 / 128 */
    const uint32_t wide = shape->layout == SINGLE_PASS_COLUMNS_256, columns = wide ? 64u : 40u;
    const uint32_t at = block * (parts ? BLOCK : columns) + (wide ? c >> 1 : c * 5u >> 4);
    uint32_t count = row[at];
    if (shape->layout == SINGLE_PASS_ONE_COPY)
        return count_limit(count * WAVE_TIMES);
    /* Four copies: a quarter, rounded up. That has the brightness of one copy, and a cell with one count shows. With 256 columns even and odd lines lie apart */
    if (wide)
        count += row[at + (parts ? columns : 4u * columns)];
    else if (count >= SINGLE_PASS_COUNT_MOST)
        return SINGLE_PASS_COUNT_MOST;    /* the unit counts no further: 70 % of a column or more on one level is full, as with one copy */
    return count_limit((count * WAVE_TIMES + 3u) >> 2);
}

void single_pass_map_rows_write(volatile uint32_t *map, uint32_t at, const uint8_t *raw, uint32_t bytes, const struct single_pass_shape *shape)
{
    static uint8_t row[CELLS];            /* the worker only: too large for its stack */
    const uint32_t blocks = shape->kind == PASS_VECTORSCOPE ? 1u : 3u; /* 256 cells a line: two lines in one row, blocks 0 and 1 */
    map += at / 4u;
    for (; bytes >= SINGLE_PASS_ROW_BYTES; bytes -= SINGLE_PASS_ROW_BYTES, raw += SINGLE_PASS_ROW_BYTES) {
        uint32_t word = 0u, bits = 0u;
        row_unpack(raw, row);
        for (uint32_t x = 0u; x < CELLS; ++x) {
            const uint32_t v = cell_count(row, x, shape) << 2 | (x / BLOCK & blocks);
            word |= v << bits;
            bits += 10u;                  /* the lowest first, without a gap: some lie over the border of two words */
            if (bits >= 32u) {
                *map++ = word;
                bits -= 32u;
                word = v >> (10u - bits);
            }
        }
    }
}
