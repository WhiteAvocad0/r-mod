/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The buttons of the quick row (quick_row.h): which one stands in which place, and its words. Numbers and letters only, nothing is read here. */
#include "quick_row.h"
#include "video_line.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define GAIN_FOUR 2u /* VIDEO_GAIN_FOUR */
#define YELLOW 0xFu /* number in Canon's table of colours */
#define POINTS 16u
#define LETTERS_HEIGHT 24u
#define GAP 2u
/* Drawn a little larger or higher than the place for the finger, which needs multiples of 4 */
#define SYMBOL_TOP 422u
#define SYMBOL_WIDTH 73u
#define SYMBOL_HEIGHT 54u
#define UPPER_TOP 314u /* Canon's level ends here */
/* The size of Canon's pictures for the symbol, CANON_PICTURE_HISTOGRAM and CANON_PICTURE_CLOSE */
#define HISTOGRAM_WIDTH 46u
#define HISTOGRAM_HEIGHT 40u
#define CLOSE_SIZE 30u
/* The viewfinder has 720 x 540 steps. The row stands right below the diagrams, which end at 328 there, above Canon's signs from 385 on, and between
 * Canon's columns of signs. */
#define FINDER_RIGHT 676u
#define FINDER_TOP 328u
#define FINDER_WIDTH 79u
#define MARK_HEIGHT 5u /* the bar under a button of the viewfinder that says "on": there the colour of the button is the focus */

struct words { char is[8], below[8]; }; /* one line, or two */
/* The rows of the viewfinder that differ. First: no finger, so no lock. Waveform: one line, so no Menu; the first row has it. Vectorscope: with the
 * diagrams of the processor, and so no Menu either */
enum {
    ROWS_OF_FINDER = QUICK_PANEL, /* they stand behind all the others */
    ROW_FIRST_FINDER = ROWS_OF_FINDER + QUICK_FIRST,
    ROW_WAVEFORM_FINDER = ROWS_OF_FINDER + QUICK_WAVEFORM,
#ifdef VIDEO_COUNTED_KINDS
    ROW_VECTOR_FINDER = ROWS_OF_FINDER + QUICK_VECTOR,
#endif
};

static const uint8_t first[] DATA = {
    QUICK_OFF, QUICK_WAVE, QUICK_VECT,
#ifdef R5_HISTOGRAM
    QUICK_HISTOGRAM,
#endif
#ifdef R5_CIE
    QUICK_CIE,
#endif
#if defined(R5_MARKERS) && R5_MARKERS
    QUICK_MARKS,
#endif
    QUICK_LOCK, QUICK_SIDE, QUICK_SIZE, QUICK_MENU,
};
static const uint8_t first_finder[] DATA = {
    QUICK_OFF, QUICK_WAVE, QUICK_VECT,
#if defined(R5_MARKERS) && R5_MARKERS
    QUICK_MARKS,
#endif
    QUICK_SIDE, QUICK_SIZE, QUICK_MENU,
};
static const uint8_t waveform[] DATA = {QUICK_BACK, QUICK_LINE, QUICK_LINE_SPOT, QUICK_ONE_LINE, QUICK_RGB, QUICK_YPBPR, QUICK_GAIN, QUICK_MENU};
static const uint8_t vector[] DATA = {QUICK_BACK, QUICK_NORMAL, QUICK_SPOT, QUICK_LINES, QUICK_GAIN, QUICK_MENU};
static const uint8_t line_number[] DATA = {QUICK_BACK, QUICK_UP_10, QUICK_UP_1, QUICK_MIDDLE, QUICK_DOWN_1, QUICK_DOWN_10};
#ifdef VIDEO_COUNTED_KINDS
static const uint8_t vector_finder[] DATA = {
    QUICK_BACK, QUICK_NORMAL, QUICK_SPOT, QUICK_LINES,
#ifdef R5_HISTOGRAM
    [QUICK_HISTOGRAM_PLACE] = QUICK_HISTOGRAM,
#endif
#ifdef R5_CIE
    [QUICK_CIE_PLACE] = QUICK_CIE,
#endif
    QUICK_GAIN,
};
_Static_assert(sizeof vector_finder <= QUICK_LINE_PLACES, "the viewfinder has one line");
#endif
static const struct { const uint8_t *buttons; uint32_t count; } rows[] DATA = {
    [QUICK_CLOSED] = {0, 0u}, [QUICK_FIRST] = {first, sizeof first}, [QUICK_WAVEFORM] = {waveform, sizeof waveform}, [QUICK_VECTOR] = {vector, sizeof vector},
    [QUICK_LINE_NUMBER] = {line_number, sizeof line_number}, [QUICK_PANEL] = {0, 0u}, /* it has lines, no places */
    [ROW_FIRST_FINDER] = {first_finder, sizeof first_finder}, [ROW_WAVEFORM_FINDER] = {waveform, sizeof waveform - 1u},
#ifdef VIDEO_COUNTED_KINDS
    [ROW_VECTOR_FINDER] = {vector_finder, sizeof vector_finder},
#endif
};
_Static_assert(sizeof first <= QUICK_PLACES && sizeof waveform <= QUICK_PLACES && sizeof vector <= QUICK_LINE_PLACES &&
               sizeof first_finder <= QUICK_LINE_PLACES && sizeof waveform - 1u <= QUICK_LINE_PLACES && sizeof line_number <= QUICK_LINE_PLACES,
               "a line ends before Canon's field for the AF method, and the viewfinder has one line");

CODE static uint32_t row_of(uint32_t look)
{
    const uint32_t row = look & LOOK_ROW, focus = look >> LOOK_FOCUS_AT & 15u;
#ifdef VIDEO_COUNTED_KINDS
    return focus && row != QUICK_CLOSED && row <= QUICK_VECTOR ? ROWS_OF_FINDER + row : row;
#else
    return focus && (row == QUICK_FIRST || row == QUICK_WAVEFORM) ? ROWS_OF_FINDER + row : row;
#endif
}

CODE uint32_t quick_row_places(uint32_t look)
{
    return rows[row_of(look)].count;
}

/* The place, the side and the size mean nothing without a diagram, and Fullscreen has one place. The vectorscope at Gain 4x has one size
 * (video_setting_values()), and the diagrams of the processor have no gain */
CODE static uint32_t is_empty(uint32_t look, uint32_t button)
{
    switch (button) {
    case QUICK_LOCK:
    case QUICK_SIDE: return !(look & LOOK_ON) || (look & LOOK_FULL);
    case QUICK_SIZE: return !(look & LOOK_ON) || ((look & (LOOK_VECTOR | LOOK_CIE)) == LOOK_VECTOR && (look >> LOOK_GAIN_AT & 3u) == GAIN_FOUR);
    case QUICK_GAIN: return look & LOOK_COUNTED;
    default: return 0u;
    }
}

CODE uint32_t quick_row_button(uint32_t look, uint32_t place)
{
    const uint32_t row = row_of(look);
    if (place >= rows[row].count)
        return QUICK_NONE;
    const uint32_t button = rows[row].buttons[place];
    return is_empty(look, button) ? QUICK_NONE : button;
}

/* Is on what the button stands for? */
CODE static uint32_t is_on(uint32_t look, uint32_t button)
{
    const uint32_t on = look & LOOK_ON, type = look >> LOOK_TYPE_AT & 7u;
    if (button >= QUICK_LINE && button <= QUICK_YPBPR)
        return button - QUICK_LINE == type;
    switch (button) {
#ifdef R5_HISTOGRAM
    case QUICK_HISTOGRAM: return on && (look & LOOK_HISTOGRAM);
#endif
#ifdef R5_CIE
    case QUICK_CIE: return on && (look & LOOK_CIE);
#endif
    case QUICK_OFF: return !on;
    case QUICK_WAVE: return on && LOOK_OF_BUTTON(look) && !(look & LOOK_VECTOR_ROW);
    case QUICK_VECT: return on && LOOK_OF_BUTTON(look) && (look & LOOK_VECTOR_ROW);
    case QUICK_MARKS: return look & LOOK_MARKS;
    case QUICK_LOCK: return look & LOOK_FREE;
    case QUICK_NORMAL: return !(look & (LOOK_SPOT | LOOK_COUNTED));
    case QUICK_SPOT: return (look & LOOK_SPOT) && !(look & LOOK_COUNTED);
    case QUICK_LINES: return look & LOOK_LINES;
    default: return 0u;
    }
}

/* The side is the one to which the diagram would go, the size and the gain are those that it has */
CODE static const struct words *words_of(uint32_t look, uint32_t button)
{
    static const struct words plain[] DATA = {
        [QUICK_OFF] = {"WFM", "Off"}, [QUICK_WAVE] = {"Wave-", "form"}, [QUICK_VECT] = {"Vector-", "scope"}, [QUICK_MARKS] = {"Marks", ""},
        [QUICK_BACK] = {"Back", ""}, [QUICK_LINE] = {"Line", ""}, [QUICK_LINE_SPOT] = {"Line", "+Spot"}, [QUICK_ONE_LINE] = {"Select", "Line"},
        [QUICK_RGB] = {"RGB", ""}, [QUICK_YPBPR] = {"YPbPr", ""},
        [QUICK_NORMAL] = {"Normal", ""}, [QUICK_SPOT] = {"Spot", ""}, [QUICK_LINES] = {"Lines", ""}, [QUICK_MENU] = {"Menu", ""},
        [QUICK_UP_10] = {"Up", "10"}, [QUICK_UP_1] = {"Up", "1"}, [QUICK_DOWN_1] = {"Down", "1"}, [QUICK_DOWN_10] = {"Down", "10"},
#ifdef R5_HISTOGRAM
        [QUICK_HISTOGRAM] = {"Histo-", "gram"},
#endif
#ifdef R5_CIE
        [QUICK_CIE] = {"CIE", ""},
#endif
    };
    static const struct words sides[] DATA = {{"< Left", ""}, {"Right >", ""}};
    static const struct words sizes[] DATA = {{"Size", "Normal"}, {"Size", "2x"}, {"Full-", "screen"}};
    static const struct words gains[] DATA = {{"Gain", "1x"}, {"Gain", "2x"}, {"Gain", "4x"}};
    static const struct words locks[] DATA = {{"Place", "Locked"}, {"Place", "Free"}};
#ifdef R5_CIE
    static const struct words measures[] DATA = {{"Measu-", "ring"}, {"Measure", "again"}};
#endif
    switch (button) {
    case QUICK_LOCK: return &locks[(look & LOOK_FREE) != 0u];
    case QUICK_SIDE: return &sides[(look & LOOK_LEFT) != 0u];
    case QUICK_SIZE: return &sizes[look >> LOOK_SIZE_AT & 3u];
    case QUICK_GAIN: return &gains[look >> LOOK_GAIN_AT & 3u];
#ifdef R5_CIE
    case QUICK_CIE: return look & LOOK_MEASURED ? &measures[1] : look & LOOK_MEASURING ? &measures[0] : &plain[button];
#endif
    default: return &plain[button];
    }
}

CODE static struct live_dialog_item *add(struct live_dialog_item *at, uint32_t kind, uint32_t colour, uint32_t x, uint32_t y, uint32_t w,
                                         uint32_t h)
{
    at->kind = (uint16_t)kind;
    at->colour = (uint16_t)colour;
    at->x = (int16_t)x;
    at->y = (int16_t)y;
    at->w = (uint16_t)w;
    at->h = (uint16_t)h;
    return at + 1;
}

CODE static struct live_dialog_item *word(struct live_dialog_item *at, uint32_t x, uint32_t y, uint32_t w, const char *letters)
{
    (void)add(at, LIVE_ITEM_WORD, 0u, x, y, w, LETTERS_HEIGHT);
    at->points = POINTS;
    for (uint32_t i = 0u; i < sizeof at->word; ++i)
        ((volatile char *)at->word)[i] = letters[i]; /* volatile: the image has no memcpy */
    return at + 1;
}

/* One word in the middle of a button, or two below each other */
CODE static struct live_dialog_item *lines(struct live_dialog_item *at, uint32_t x, uint32_t y, uint32_t w, const struct words *words)
{
    if (!words->below[0])
        return word(at, x, y + (QUICK_HEIGHT - LETTERS_HEIGHT) / 2u, w, words->is);
    at = word(at, x, y + 3u, w, words->is);
    return word(at, x, y + 3u + LETTERS_HEIGHT, w, words->below);
}

/* The button in the middle has the number of the line below its word */
CODE static struct live_dialog_item *number(struct live_dialog_item *at, uint32_t x, uint32_t y, uint32_t w, uint32_t line)
{
    static const char line_word[8] DATA = "Line";
    struct words words;
    for (uint32_t i = 0u; i < sizeof words.is; ++i)
        ((volatile char *)words.is)[i] = line_word[i]; /* volatile: the image has no memcpy and no memset */
    for (uint32_t i = 0u; i < sizeof words.below; ++i)
        ((volatile char *)words.below)[i] = 0;
    (void)video_number_text(line, words.below);
    return lines(at, x, y, w, &words);
}

CODE static struct live_dialog_item *button_at(struct live_dialog_item *at, uint32_t look, uint32_t line, uint32_t place, uint32_t x, uint32_t y)
{
    const uint32_t button = quick_row_button(look, place), focus = look >> LOOK_FOCUS_AT & 15u;
    if (button == QUICK_NONE)
        return at;
    const uint32_t on = is_on(look, button), bright = focus ? focus == place + 1u : on, w = (focus ? FINDER_WIDTH : QUICK_WIDTH) - GAP;
    at = add(at, LIVE_ITEM_BUTTON, bright ? LIVE_BUTTON_CHOSEN : look & LOOK_SOLID ? LIVE_BUTTON_SOLID : LIVE_BUTTON_USUAL, x, y, w, QUICK_HEIGHT);
    at = button == QUICK_MIDDLE ? number(at, x, y, w, line) : lines(at, x, y, w, words_of(look, button));
    return focus && on ? add(at, LIVE_ITEM_FIELD, YELLOW, x, y + QUICK_HEIGHT, w, MARK_HEIGHT) : at;
}

/* Grounds for the lines of the row and for the symbol. They come first, so the buttons lie on them */
CODE static struct live_dialog_item *grounds(struct live_dialog_item *at, uint32_t display, uint32_t lower, uint32_t upper)
{
    if (display)
        return add(at, LIVE_ITEM_GROUND, 0u, FINDER_RIGHT - lower * FINDER_WIDTH, FINDER_TOP, lower * FINDER_WIDTH, QUICK_HEIGHT + MARK_HEIGHT);
    at = add(at, LIVE_ITEM_GROUND, 0u, QUICK_SYMBOL_LEFT, SYMBOL_TOP, SYMBOL_WIDTH, SYMBOL_HEIGHT);
    at = add(at, LIVE_ITEM_GROUND, 0u, QUICK_RIGHT - lower * QUICK_WIDTH, QUICK_TOP, lower * QUICK_WIDTH, QUICK_HEIGHT);
    return upper ? add(at, LIVE_ITEM_GROUND, 0u, QUICK_RIGHT - upper * QUICK_WIDTH, UPPER_TOP, upper * QUICK_WIDTH, QUICK_HEIGHT) : at;
}

/* The button that opens the row, and closes it */
CODE static struct live_dialog_item *symbol(struct live_dialog_item *at, uint32_t look)
{
    const uint32_t open = look & LOOK_ROW, w = open ? CLOSE_SIZE : HISTOGRAM_WIDTH, h = open ? CLOSE_SIZE : HISTOGRAM_HEIGHT;
    at = add(at, LIVE_ITEM_BUTTON, look & LOOK_SOLID ? LIVE_BUTTON_SOLID : LIVE_BUTTON_USUAL, QUICK_SYMBOL_LEFT, SYMBOL_TOP, SYMBOL_WIDTH, SYMBOL_HEIGHT);
    return add(at, LIVE_ITEM_PICTURE, open ? CANON_PICTURE_CLOSE : CANON_PICTURE_HISTOGRAM, QUICK_SYMBOL_LEFT + (SYMBOL_WIDTH - w) / 2u,
               SYMBOL_TOP + (SYMBOL_HEIGHT - h) / 2u, w, h);
}

CODE uint32_t quick_row_items(uint32_t display, uint32_t look, uint32_t line, struct live_dialog_item *out)
{
    const uint32_t places = quick_row_places(look), lower = places < QUICK_LINE_PLACES ? places : QUICK_LINE_PLACES;
    const uint32_t right = display ? FINDER_RIGHT : QUICK_RIGHT, width = display ? FINDER_WIDTH : QUICK_WIDTH;
    struct live_dialog_item *at = out;
    if (places && (look & LOOK_SOLID))
        at = grounds(at, display, lower, places - lower);
    if (!display)
        at = symbol(at, look);
    for (uint32_t place = 0u; place < places; ++place) {
        const uint32_t end = place < lower ? lower : places, y = display ? FINDER_TOP : place < lower ? QUICK_TOP : UPPER_TOP;
        at = button_at(at, look, line, place, right - (end - place) * width, y);
    }
    return (uint32_t)(at - out);
}
