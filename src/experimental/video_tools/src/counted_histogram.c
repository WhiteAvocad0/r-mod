/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Histogram as a diagram over the live picture (--histogram, counted.h): how many points of the picture have each of the 256 levels, dark at the left.
 *
 * Canon counts each live picture for its own histogram, whether that is on the screen or not: brightness, red, green and blue. Here these numbers are
 * read and drawn, larger than Canon's and where the waveform would stand. Whether it is the brightness or the three colours side by side says Canon's
 * own setting [Histogram disp] in its menu. Of an image in playback the processor counts the points itself (--playback-scopes, counted_measure.c).
 *
 * A column is full when one level has 1/32 of all points of the picture. So a plain wall is cut at the top and a normal picture fills the diagram. */
#include "counted.h"
#include "counted_picture.h"
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct counted_histogram_state counted_histogram_state;
#define S counted_histogram_state
#define LEVELS 256u
/* Canon's record of its last count */
#define RECORD_POINTS 4u /* points of the picture that were counted */
#define RECORD_TABLES 8u /* where the four tables are, one word for each level: brightness, red, green, blue */
#define RECORD_BYTES 0x18u
#define TABLES 4u
#define POINTS_LEAST 1024u
#define POINTS_END 0x400000u /* below it no product in height() runs over */
/* Canon's copy of the settings for its GUI */
#define SETTING_HISTOGRAM 0x520u /* 1: RGB */

#define COLUMNS 512u
#define QUARTER 128u
#define FULL_FROM 5u    /* a level with 1/32 of the points fills the height */
#define LIGHT 254u
#define SCALE_LIGHT 255u /* these cells have the colour of the lines (scopes_plan.c) */
#define GRAY 220u
#define LINES_AT 5u /* in the colours of the plan: that of the lines, behind the display and the background */

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

CODE uint32_t counted_histogram_rgb(void)
{
    const uint32_t settings = word(CANON_GUI_SETTINGS);
    return scopes_pointer_ok(settings, SETTING_HISTOGRAM + 4u) && word(settings + SETTING_HISTOGRAM) == 1u;
}

/* The window of the waveform. Its colours are those of the parade, or a light gray for the brightness */
CODE void counted_histogram_plan(uint32_t rgb, uint32_t finder)
{
    struct scopes_plan *const plan = &scopes_state.plan;
    uint32_t lines[3];
    (void)scopes_plan_make(rgb ? SCOPES_PARADE : SCOPES_WAVEFORM, 2048u, 1080u, plan); /* the size is for the unit only, and this one it knows */
    for (uint32_t i = 0u; i < 3u; ++i)
        lines[i] = plan->colour[LINES_AT + i];
    scopes_look(plan, SCOPES_WAVEFORM, finder);
    for (uint32_t i = 0u; i < 3u; ++i) /* a spot of the waveform has given these cells its own colour */
        plan->colour[LINES_AT + i] = lines[i];
    plan->spot = plan->line = plan->area[6] = 0u; /* what a type of the waveform counts apart, scopes_marks.c would show in the picture */
    plan->layer[11] = COUNTED_ROWS; /* a gain of the waveform leaves its lowest line out */
    S.last = plan->layer[10] - 1u;
    for (uint32_t i = 9u; !rgb && i < sizeof plan->colour / sizeof *plan->colour; i += 4u) /* behind the display, the background and the lines */
        plan->colour[i] = plan->colour[i + 1u] = plan->colour[i + 2u] = GRAY;
}

/* Where the four tables are, and how many points were counted. 0: this is no whole record. Canon writes it word by word on the other core. */
CODE static uint32_t record(uint32_t table[TABLES])
{
    const uint32_t at = word(CANON_HISTOGRAM_COUNT);
    if (!scopes_pointer_ok(at, RECORD_BYTES))
        return 0u;
    for (uint32_t i = 0u; i < TABLES; ++i) {
        table[i] = word(at + RECORD_TABLES + 4u * i);
        if (!scopes_pointer_ok(table[i], 4u * LEVELS) || table[i] != table[0] + 4u * LEVELS * i)
            return 0u;
    }
    const uint32_t points = word(at + RECORD_POINTS);
    return points >= POINTS_LEAST && points < POINTS_END ? points : 0u;
}

/* How high a column is. Without a division, which this processor does not have: bit by bit, from the highest one on */
CODE static uint32_t height(uint32_t count, uint32_t points)
{
    if (count >= (points + (1u << FULL_FROM) - 1u) >> FULL_FROM)
        return COUNTED_ROWS;
    const uint32_t scaled = count * (COUNTED_ROWS << FULL_FROM);
    uint32_t high = 0u;
    for (uint32_t bit = COUNTED_ROWS / 2u; bit; bit >>= 1)
        if ((high + bit) * points <= scaled)
            high += bit;
    return high;
}

/* One number of Canon's, and all of them so far in one sum */
CODE static uint32_t number(uint32_t address, uint32_t *sum)
{
    const uint32_t count = word(address);
    *sum = *sum * 33u + count; /* the plain sum would be the same for each picture: all its points */
    return count;
}

/* Two columns for each level */
CODE static uint32_t brightness(uint32_t table, uint32_t points)
{
    uint32_t sum = 0u;
    for (uint32_t level = 0u; level < LEVELS; ++level)
        S.bar[2u * level] = S.bar[2u * level + 1u] = (uint8_t)height(number(table + 4u * level, &sum), points);
    return sum;
}

/* Red, green and blue side by side, and in a column the larger one of two levels. The last quarter stays empty */
CODE static uint32_t colours(const uint32_t table[TABLES], uint32_t points)
{
    uint32_t sum = 0u;
    for (uint32_t x = 0u; x < COLUMNS; ++x) {
        uint32_t high = 0u;
        if (x < 3u * QUARTER) {
            const uint32_t at = table[1u + x / QUARTER] + 8u * (x % QUARTER), one = number(at, &sum), other = number(at + 4u, &sum);
            high = height(one > other ? one : other, points);
        }
        ((volatile uint8_t *)S.bar)[x] = (uint8_t)high; /* volatile: the image has no memset */
    }
    return sum;
}

CODE uint32_t counted_histogram_take(uint32_t rgb)
{
    uint32_t table[TABLES], again[TABLES];
    const uint32_t points = record(table);
    if (!points)
        return COUNTED_NO_NUMBERS;
    const uint32_t sum = rgb ? colours(table, points) : brightness(table[0], points);
    if (record(again) != points || again[0] != table[0]) /* the next picture was counted meanwhile, and these numbers may be of both */
        return COUNTED_NO_NUMBERS;
    if (table[0] == S.table && sum == S.sum) /* each picture has other tables, so this is the last one still */
        return COUNTED_OLD;
    S.table = table[0];
    S.sum = sum;
    return COUNTED_FINE;
}

#ifdef R5_PLAYBACK
/* Four tables one after the other, as Canon has them: brightness, red, green, blue. 256 levels each, so four codes are one level */
CODE void counted_histogram_points(const uint8_t *points, uint32_t pairs, uint32_t old, volatile uint16_t *const half[2])
{
    for (; pairs; --pairs, points += 5) {
        struct counted_pair pair;
        uint32_t rgb[2][3];
        counted_pair_read(&pair, points);
        counted_unit_rgb(&pair, old, rgb);
        for (uint32_t i = 0u; i < 2u; ++i) {
            counts_add(half, pair.y[i] >> 2);
            for (uint32_t k = 0u; k < 3u; ++k)
                counts_add(half, (k + 1u) * LEVELS + (rgb[i][k] >> 2));
        }
    }
}

/* counts_add() counts each point twice. A count that has reached its end is higher than a full column all the same */
CODE void counted_histogram_bars(uint32_t rgb, uint32_t points, volatile uint16_t *const half[2])
{
    for (uint32_t x = 0u; x < COLUMNS; ++x) {
        uint32_t count = half[0][x / 2u];
        if (rgb) { /* the larger one of two levels, and nothing in the last quarter */
            const uint32_t at = LEVELS + x / QUARTER * LEVELS + 2u * (x % QUARTER), one = x < 3u * QUARTER ? half[0][at] : 0u;
            const uint32_t other = x < 3u * QUARTER ? half[0][at + 1u] : 0u;
            count = one > other ? one : other;
        }
        ((volatile uint8_t *)S.bar)[x] = (uint8_t)height(count, 2u * points);
    }
}
#endif

/* A line of the map, the highest one first */
CODE void counted_histogram_line(uint32_t row, uint32_t scale, volatile uint32_t *line)
{
    const uint32_t above = COUNTED_ROWS - 1u - row;
    struct counted_cells cells = {line, 0u, 0u};
    for (uint32_t x = 0u; x < COLUMNS; ++x) {
        const uint32_t on_line = scale && (x % QUARTER < 2u || x + 1u == S.last || x == S.last);
        counted_put(&cells, (S.bar[x] > above ? LIGHT : on_line ? SCALE_LIGHT : 0u) << 2 | x / QUARTER);
    }
}
