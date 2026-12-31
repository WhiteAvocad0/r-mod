/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation, in the memory of a finished diagram.
 * Opt-in --scopes (scopes.h): the lines, boxes and letters that make a diagram readable. Without them it shows a shape, but not which
 * brightness or which colour it stands for.
 *
 *   waveform, parade   a line with its number at 0, 25, 50, 75 and 100 percent of the picture's brightness signal
 *   vectorscope        a circle, a cross on gray, a box with letters where each colour of a 75 % colour bar has to be: R, Mg, B, Cy, G, Yl,
 *                      and the line of skin tones
 *
 * The processor writes them into the finished map, before the display gets it. They stand below the trace: a cell that belongs to
 * the trace stays as it is. All places are calculated here, from the published factors of ITU-R BT.709 and BT.2020 and from the scale
 * in which the unit counts. No division: the processor has no instruction for it. */
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* ---- one cell of a map ----
 * A cell has 10 bits, packed without gaps: 8 bits how many points of the picture fell into it, above 2 bits with the quarter of the line
 * that it is in. The unit counts up to 254; 255 has a colour of its own on the display, and the lines use that. */
#define CELL_BITS 10u
#define CELL_LINE 0x3FCu  /* the 8 bits, as 255 */
#define CELL_TRACE 0x40u  /* 16 of 255: from here on a cell is seen as part of the trace. A weaker one would only leave a gap in a line */
#define WORD_BITS 32u
#define NOWHERE UINT32_MAX

/* The two words of the map that were used last. This memory is not cached, so each access is a way to the memory and back, and most
 * neighbouring cells share a word. A cell can lie in two words, which then have different places here. */
struct pen {
    volatile uint32_t *map;
    uint32_t line_words;     /* from one line of the map to the next */
    uint32_t columns, lines; /* nothing is drawn outside */
    uint32_t at[2], word[2], changed[2];
};

CODE static void put_back(struct pen *pen, uint32_t place)
{
    if (pen->changed[place])
        pen->map[pen->at[place]] = pen->word[place];
    pen->changed[place] = 0u;
}

/* Where this word of the map stands in the pen */
CODE static uint32_t fetch(struct pen *pen, uint32_t at)
{
    const uint32_t place = at & 1u;
    if (pen->at[place] != at) {
        put_back(pen, place);
        pen->at[place] = at;
        pen->word[place] = pen->map[at];
    }
    return place;
}

/* Sets bits of a word, and notes only a real change */
CODE static void set_bits(struct pen *pen, uint32_t place, uint32_t bits)
{
    pen->changed[place] |= (pen->word[place] & bits) != bits;
    pen->word[place] |= bits;
}

CODE static void plot(struct pen *pen, int32_t x, int32_t y)
{
    if ((uint32_t)x >= pen->columns || (uint32_t)y >= pen->lines) /* a negative number is a large one here */
        return;
    const uint32_t bit = (uint32_t)x * CELL_BITS, at = (uint32_t)y * pen->line_words + bit / WORD_BITS, shift = bit % WORD_BITS;
    const uint32_t in_next = shift + CELL_BITS > WORD_BITS, low = fetch(pen, at), high = low ^ 1u;
    uint32_t cell = pen->word[low] >> shift;
    if (in_next)
        cell |= pen->word[fetch(pen, at + 1u)] << (WORD_BITS - shift);
    if ((cell & CELL_LINE) >= CELL_TRACE)
        return; /* the trace, or a line that is there already */
    set_bits(pen, low, CELL_LINE << shift);
    if (in_next)
        set_bits(pen, high, CELL_LINE >> (WORD_BITS - shift));
}

/* ---- letters ----
 * Five columns and seven rows, the first column in the highest of five bits. Each point is two cells wide. */
#define GLYPH_COLUMNS 5
#define GLYPH_ROWS 7
#define GLYPH_STEP 12 /* cells from one letter to the next */
static const struct glyph {
    char letter;
    uint8_t rows[GLYPH_ROWS];
} glyphs[] DATA = {
    {'0', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x04, 0x08, 0x08}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}, {'g', {0x00, 0x0F, 0x11, 0x11, 0x0F, 0x01, 0x0E}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}}, {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'y', {0x00, 0x11, 0x11, 0x11, 0x0F, 0x01, 0x0E}}, {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}}, {'l', {0x0C, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
};

/* One letter; tall: 2 lines of the map for a row of the letter, or 1 where the display shows each line twice */
CODE static void draw_letter(struct pen *pen, int32_t x, int32_t y, int32_t tall, char letter)
{
    const struct glyph *glyph = glyphs;
    while (glyph->letter != letter)
        if (++glyph == glyphs + sizeof glyphs / sizeof *glyphs)
            return;
    for (int32_t row = 0; row < GLYPH_ROWS * tall; ++row)
        for (int32_t column = 0; column < 2 * GLYPH_COLUMNS; ++column)
            if (glyph->rows[tall == 2 ? row >> 1 : row] >> (GLYPH_COLUMNS - 1 - (column >> 1)) & 1)
                plot(pen, x + column, y + row);
}

/* ---- waveform and parade ---- */
#define LEVELS 5u
#define DASH 4 /* cells: the lines between the lowest and the highest are dashed */
#define TEXT_FROM 2
static const char level_names[LEVELS][4] DATA = {"0", "25", "50", "75", "100"};

/* The codes of the picture signal: 10 bits. Canon Log and Canon Log 3 have 0 to 100 % at 64 to 940, the others at 0 to 1023. */
CODE static uint32_t code_of_zero(uint32_t signal)
{
    return signal == SCOPES_SIGNAL_LOG ? 64u : 0u;
}

CODE static uint32_t code_range(uint32_t signal)
{
    return signal == SCOPES_SIGNAL_LOG ? 876u : 1023u;
}

/* Their colour differences have another range than the brightness: 64 to 960 */
CODE static uint32_t colour_range(uint32_t signal)
{
    return signal == SCOPES_SIGNAL_LOG ? 896u : 1023u;
}

CODE static void draw_levels(struct pen *pen, uint32_t signal)
{
    for (uint32_t i = 0u; i < LEVELS; ++i) {
        /* The unit counts a point of level L in line 127 - L / 8 */
        const int32_t y = 127 - (int32_t)((code_of_zero(signal) + (code_range(signal) * i >> 2)) >> 3);
        const uint32_t dashed = i && i != LEVELS - 1u;
        for (int32_t x = 0; x < (int32_t)pen->columns; ++x)
            if (!dashed || !(x & DASH))
                plot(pen, x, y);
        /* The number stands on its line, and below it where there is no room */
        int32_t at = TEXT_FROM;
        for (const char *c = level_names[i]; *c; ++c, at += GLYPH_STEP)
            draw_letter(pen, at, y < GLYPH_ROWS + 2 ? y + 2 : y - GLYPH_ROWS - 1, 1, *c);
    }
}

/* ---- vectorscope ---- */

/* The factors of a standard for picture signals, times 4096: how much red, green and blue there is in Y (together 1), then the factors
 * of Cb = (B - Y) / (2 - 2 x blue) and Cr = (R - Y) / (2 - 2 x red). */
struct standard {
    int32_t red, green, blue, cb, cr;
};
static const struct standard standards[2] DATA = {
    {871, 2929, 296, 2207, 2601}, /* BT.709: 0.2126, 0.7152, 0.0722: the normal picture */
    {1076, 2777, 243, 2177, 2778} /* BT.2020: 0.2627, 0.6780, 0.0593: Canon Log, Canon Log 3 and HDR PQ */
};

struct vector {
    int32_t cb, cr;
};

/* The colour differences of a colour, in the unit of its red, green and blue */
CODE static struct vector place_of(const struct standard *s, int32_t red, int32_t green, int32_t blue)
{
    const int32_t y = (s->red * red + s->green * green + s->blue * blue + 2048) >> 12;
    const struct vector v = {((blue - y) * s->cb + 2048) >> 12, ((red - y) * s->cr + 2048) >> 12};
    return v;
}

/* The unit counts a point in column (512 + Cb) / 4 and line 255 - (512 + Cr) / 4 */
#define MIDDLE_X 128
#define MIDDLE_Y 127
#define COLUMN(cb) ((512 + (cb)) >> 2)
#define LINE(cr) (255 - ((512 + (cr)) >> 2))
#define RADIUS 125   /* cells. Nearly the edge of the diagram, which is the strongest blue or red difference that a signal can have */
#define BOX 5        /* cells from its middle to its side */
#define TEXT_AWAY 15 /* from the middle of a box to the middle of its letters */

/* The colours of the bar. The letters stand on the side of their box that is free of the cross and of the circle. */
static const struct target {
    uint32_t red, green, blue;
    int32_t text; /* down from the box */
    char name[3];
} targets[] DATA = {
    {1u, 0u, 0u, TEXT_AWAY, "R"},   {1u, 0u, 1u, TEXT_AWAY, "Mg"},  {0u, 0u, 1u, TEXT_AWAY, "B"},
    {0u, 1u, 1u, -TEXT_AWAY, "Cy"}, {0u, 1u, 0u, -TEXT_AWAY, "G"}, {1u, 1u, 0u, -TEXT_AWAY, "Yl"},
};

CODE static void draw_target(struct pen *pen, const struct standard *standard, uint32_t signal, const struct target *t)
{
    const int32_t full = (int32_t)(colour_range(signal) * 3u >> 2); /* 75 % */
    const struct vector v = place_of(standard, t->red ? full : 0, t->green ? full : 0, t->blue ? full : 0);
    const int32_t x = COLUMN(v.cb), y = LINE(v.cr);
    for (int32_t i = -BOX; i <= BOX; ++i) {
        plot(pen, x + i, y - BOX);
        plot(pen, x + i, y + BOX);
        plot(pen, x - BOX, y + i);
        plot(pen, x + BOX, y + i);
    }
    const int32_t wide = t->name[1] ? GLYPH_STEP + 2 * GLYPH_COLUMNS : 2 * GLYPH_COLUMNS;
    draw_letter(pen, x - (wide >> 1), y + t->text - GLYPH_ROWS, 2, t->name[0]);
    if (t->name[1])
        draw_letter(pen, x - (wide >> 1) + GLYPH_STEP, y + t->text - GLYPH_ROWS, 2, t->name[1]);
}

/* A circle in whole numbers: from the side up to the diagonal, and each point eight times. "off" is how far the point is outside. */
CODE static void draw_circle(struct pen *pen)
{
    int32_t x = RADIUS, y = 0, off = 1 - RADIUS;
    while (y <= x) {
        for (uint32_t i = 0u; i < 4u; ++i) {
            const int32_t sx = i & 1u ? -1 : 1, sy = i & 2u ? -1 : 1;
            plot(pen, MIDDLE_X + sx * x, MIDDLE_Y + sy * y);
            plot(pen, MIDDLE_X + sx * y, MIDDLE_Y + sy * x);
        }
        ++y;
        if (off > 0)
            off -= 2 * --x;
        off += 2 * y + 1;
    }
}

/* Skin of every kind has nearly the same hue, and differs in brightness and strength. The usual line of a vectorscope for it stands 33
 * degrees left of the upper half of the cross, and it stands there for every picture. Its length is 117 cells; sine and cosine of 33 degrees
 * times that, for each of 128 steps, times 4096. */
#define SKIN_STEPS 128
#define SKIN_LEFT 2039
#define SKIN_UP 3140

CODE static void draw_skin_line(struct pen *pen)
{
    for (int32_t i = 0; i < SKIN_STEPS; ++i)
        plot(pen, MIDDLE_X - ((SKIN_LEFT * i + 2048) >> 12), MIDDLE_Y - ((SKIN_UP * i + 2048) >> 12));
}

CODE static void draw_colours(struct pen *pen, uint32_t signal)
{
    const struct standard *standard = &standards[signal == SCOPES_SIGNAL_NORMAL ? 0 : 1];
    for (int32_t i = -RADIUS; i <= RADIUS; ++i) {
        plot(pen, MIDDLE_X + i, MIDDLE_Y);
        plot(pen, MIDDLE_X, MIDDLE_Y + i);
    }
    draw_circle(pen);
    draw_skin_line(pen);
    for (uint32_t i = 0u; i < sizeof targets / sizeof *targets; ++i)
        draw_target(pen, standard, signal, &targets[i]);
}

CODE void scopes_lines_draw(const struct scopes_plan *plan, uint32_t scope, uint32_t signal, volatile uint32_t *map)
{
    struct pen pen;
    pen.map = map;
    pen.line_words = plan->layer[4] * CELL_BITS / WORD_BITS;
    pen.columns = plan->layer[10];
    pen.lines = plan->layer[11];
    pen.at[0] = pen.at[1] = NOWHERE;
    pen.changed[0] = pen.changed[1] = 0u;
    if (scope == SCOPES_VECTORSCOPE)
        draw_colours(&pen, signal);
    else
        draw_levels(&pen, signal);
    put_back(&pen, 0u);
    put_back(&pen, 1u);
}
