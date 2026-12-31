/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * Opt-in --playback-scopes (counted_picture.h): waveform, parade and vectorscope of an image in playback, counted by the processor in the way in which the
 * waveform unit counts the live picture. So a diagram means the same in both, with the same types, gains and lines.
 *
 *   waveform     each pair of points stands in the column of its place, at the height of its mean brightness
 *   parade       the same three times, for red, green and blue, or for Y, Pb and Pr, in 128 columns each
 *   vectorscope  the second point of each pair stands in the cell of its two colour differences */
#include "counted.h"
#include "counted_picture.h"
#include "scopes.h"
#include "scopes_trace.h"
#include "video_menu.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct counted_unit_state counted_unit_state;
#define S counted_unit_state
#define COLUMNS 512u
#define PART 128u   /* columns of a third of the parade */
#define ROWS 128u
#define LEVELS 1024u
#define FULL_LIGHT 254u /* 255 is the colour of the lines */
#define FACTOR_BITS 14u
#define LINES_AT 5u /* in the colours of the plan: that of the lines, behind the display and the background */

/* The words for the layer are those of the live view. What the unit would be told is kept here, and what scopes_marks.c would show in the live picture
 * is taken out: Canon's frames are not on the screen in playback. So the spot and the one line are not counted apart either, because nobody could tell
 * where they are: it is the whole image, and the lines keep their colour */
CODE void counted_unit_plan(uint32_t finder)
{
    struct scopes_plan *const plan = &scopes_state.plan;
    uint32_t lines[3];
    S.kind = video_choice() & VIDEO_SCOPE;
    (void)scopes_plan_make(S.kind, 2048u, 1080u, plan); /* the size is for the unit only, and this one it knows */
    for (uint32_t i = 0u; i < 3u; ++i)
        lines[i] = plan->colour[LINES_AT + i];
    scopes_look(plan, S.kind, finder);
    for (uint32_t i = 0u; i < 3u; ++i)
        plan->colour[LINES_AT + i] = lines[i];
    scopes_state.scope = S.kind;
    S.ypbpr = plan->area[6] == SCOPES_YPBPR;
    S.gain = plan->levels[0];
    S.first = plan->levels[1] ? plan->levels[1] * LEVELS / 100u - 1u : 0u; /* as scopes_lines.c draws them */
    plan->spot = plan->line = 0u;
    plan->area[6] = S.ypbpr ? SCOPES_YPBPR : 0u; /* scopes_lines.c asks for it */
}

CODE void counted_unit_begin(const struct counted_picture *picture, uint32_t points)
{
    const uint32_t pairs = picture->width / 2u, wave = S.kind == SCOPES_WAVEFORM;
    S.columns = !wave ? PART : pairs < COLUMNS ? pairs : COLUMNS;
    S.step = counted_quotient(S.columns << 16, pairs, 17u);
    /* the unit has 512 columns of the waveform, and 128 for each part of the parade */
    S.factor = counted_quotient((wave ? UNIT_POINTS / COLUMNS * S.columns : UNIT_POINTS) << FACTOR_BITS, points, 17u);
    S.old = picture->matrix == PICTURE_601;
    S.signal = picture->curve == PICTURE_PQ ? SCOPES_SIGNAL_PQ
             : picture->curve == PICTURE_CANON_LOG || picture->curve == PICTURE_CANON_LOG_3 ? SCOPES_SIGNAL_LOG : SCOPES_SIGNAL_NORMAL;
}

CODE static uint32_t limit(int32_t code)
{
    return code < 0 ? 0u : code >= (int32_t)LEVELS ? LEVELS - 1u : (uint32_t)code;
}

/* By BT.709, as the unit does it for each live picture (scopes_matrix), or by BT.601; 4096 is 1. HDR PQ and Canon Log are coded by BT.2020. For them red,
 * green and blue are those of the live diagrams, and differences() goes the same way back, so that Cb and Cr stand where scopes_lines.c has the boxes of
 * BT.2020 */
CODE void counted_unit_rgb(const struct counted_pair *pair, uint32_t old, uint32_t rgb[2][3])
{
    const int32_t cb = (int32_t)pair->cb - 512, cr = (int32_t)pair->cr - 512;
    const int32_t red = (old ? 5743 : 6450) * cr, blue = (old ? 7258 : 7601) * cb;
    const int32_t green = old ? -1410 * cb - 2925 * cr : -767 * cb - 1917 * cr;
    for (uint32_t i = 0u; i < 2u; ++i) {
        rgb[i][0] = limit((int32_t)pair->y[i] + ((red + 2048) >> 12));
        rgb[i][1] = limit((int32_t)pair->y[i] + ((green + 2048) >> 12));
        rgb[i][2] = limit((int32_t)pair->y[i] + ((blue + 2048) >> 12));
    }
}

/* Red, green and blue to Y, Cb and Cr of BT.709, 0 is 512 for the last two; 1024 is 1 */
CODE static void differences(uint32_t colour[3])
{
    const int32_t r = (int32_t)colour[0], g = (int32_t)colour[1], b = (int32_t)colour[2];
    colour[0] = limit((218 * r + 732 * g + 74 * b + 512) >> 10);
    colour[1] = limit(((-117 * r - 395 * g + 512 * b + 512) >> 10) + 512);
    colour[2] = limit(((512 * r - 465 * g - 47 * b + 512) >> 10) + 512);
}

/* The level in the part of the levels that fills the height. All that is darker counts as its first level, all that is brighter as one above it */
CODE static uint32_t in_range(uint32_t level)
{
    const uint32_t levels = LEVELS >> S.gain, above = level > S.first ? level - S.first : 0u;
    return above < levels ? above : levels;
}

/* A pair of points in one column, at the height of their mean */
CODE static void add_levels(uint32_t column, uint32_t one, uint32_t other, volatile uint16_t *const half[2])
{
    const uint32_t up = (in_range(one) + in_range(other)) >> (4u - S.gain);
    if (up < ROWS) /* else it is brighter than what is shown */
        counts_add(half, (ROWS - 1u - up) * COLUMNS + column);
}

CODE static void add_vector(const uint32_t colour[3], volatile uint16_t *const half[2])
{
    counts_add(half, (255u - (colour[2] >> 2)) << 8 | colour[1] >> 2);
}

CODE static void add_colours(const struct counted_pair *pair, uint32_t column, volatile uint16_t *const half[2])
{
    uint32_t colour[2][3];
    counted_unit_rgb(pair, S.old, colour);
    if (S.kind == SCOPES_VECTORSCOPE || S.ypbpr) {
        differences(colour[0]);
        differences(colour[1]);
    }
    if (S.kind == SCOPES_VECTORSCOPE) {
        add_vector(colour[1], half);
        return;
    }
    for (uint32_t i = 0u; i < 3u; ++i)
        add_levels(column + i * PART, colour[0][i], colour[1][i], half);
}

CODE void counted_unit_points(const uint8_t *points, uint32_t pairs, volatile uint16_t *const half[2])
{
    uint32_t at = 0u;
    for (; pairs; --pairs, points += 5, at += S.step) {
        struct counted_pair pair;
        counted_pair_read(&pair, points);
        if (S.kind == SCOPES_WAVEFORM)
            add_levels(at >> 16, pair.y[0], pair.y[1], half);
        else
            add_colours(&pair, at >> 16, half);
    }
}

/* Two lines of 256 cells for the vectorscope, one of 512 for the others; that is the same in memory, but for the number of the quarter */
CODE void counted_unit_row(uint32_t row, volatile uint16_t *const half[2], volatile uint32_t *map)
{
    struct counted_cells cells = {map, 0u, 0u};
    const uint32_t quarters = S.kind == SCOPES_VECTORSCOPE ? 1u : 3u;
    for (uint32_t x = 0u; x < COLUMNS; ++x) {
        const uint32_t cell = row * COLUMNS + (S.kind == SCOPES_WAVEFORM ? x * S.columns / COLUMNS : x); /* a narrow picture is spread */
        const uint32_t count = half[cell / COUNTS_HALF][cell % COUNTS_HALF], light = count * S.factor >> FACTOR_BITS;
        counted_put(&cells, (light < FULL_LIGHT ? light : FULL_LIGHT) << 2 | (x / PART & quarters));
    }
}

/* The same lines as over the live picture (scopes.c): the scale, and the levels of Canon's zebra */
CODE void counted_unit_finish(volatile uint32_t *map)
{
    const struct scopes_plan *const plan = &scopes_state.plan;
    const uint32_t vector = S.kind == SCOPES_VECTORSCOPE, signal = scopes_look_signal(S.signal);
    const uint32_t scale = video_setting_is(vector ? VIDEO_SET_VECTOR_SCALE : VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON);
    scopes_trace_run(map, 0, video_setting_used(VIDEO_SET_TRACE_ATTACK), video_setting_used(VIDEO_SET_TRACE_PERSISTENCE), SCOPES_CELL_LINE(plan));
    if (!vector && video_setting_is(VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA)) {
        uint32_t percent[2];
        scopes_zebra(percent);
        scopes_lines_zebra(plan, signal, percent, scale, map);
    } else if (scale) {
        scopes_lines_draw(plan, S.kind, signal, map);
    }
}
