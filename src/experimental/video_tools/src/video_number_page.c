/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The page for a number (video_number_page.h): opening it, and what Canon calls while it is open. All of it runs on Canon's task for its GUI.
 *
 * Canon's own code draws the items, moves the focus and says what a finger means. Which key does what is decided here, because the dials and "up" change a
 * digit on this page, where on the other pages they move the focus. */
#include "live_dialog.h"
#include "video_line.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct video_number_state video_number_state;
#define S video_number_state
#define A video_page_api
#define B video_number_api
_Static_assert(sizeof(struct video_number_state) == 188u, "tools/video_page.py OBJECTS");

/* Canon's events and the answers to them */
#define NOT_OURS 100u
#define USED 101u
#define EVENT_KEYS 0x800u
#define EVENT_SET 0x83Cu
#define EVENT_STICK_PRESSED 0x816u
/* Properties of a digit */
#define DIGIT_HIGHEST 0x000C2300u
#define DIGIT_VALUE 0x000C2400u
#define LINE_OF_TEXT 0x0000000Bu
/* What a finger is on, and what Canon's function answers. For an arrow: pressed, held on, let go */
enum { TOUCH_DIGIT, TOUCH_ARROW, TOUCH_BUTTON, TOUCH_KINDS };
#define TAPPED 1u
#define TAKE_FOCUS 2u
#define ARROW_PRESSED 1u
#define ARROW_REPEATS 6u
#define ARROW_FREE 4u
#define ROM_START 0xE0000000u
#define LINES_USUAL 1080u
#define RAM_FIRST 0x1000u
#define RAM_END 0x40000000u

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_finger(uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state)
{
    return ((uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t *))(uintptr_t)function)(focus, item, action, state);
}
CODE static uint32_t native_arrow(uint32_t function, uint32_t action, uint32_t *state)
{
    return ((uint32_t(*)(uint32_t, uint32_t *))(uintptr_t)function)(action, state);
}
const struct video_number_api video_number_api DATA = {
    native_finger,
    native_arrow,
    (void (*)(uint32_t, uint32_t(*)[4], uint32_t))CANON_PAGE_FRAMES,
    (void (*)(uint32_t, uint32_t))CANON_PAGE_FOCUS,
    (uint32_t(*)(void))CANON_TOUCH_IS_ON,
    (void (*)(uint32_t, const struct video_number_pair *, uint32_t))CANON_TOUCH_ONLY,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_TOUCH_LOOK,
    (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DIALOG_MOVE,
};
#endif

/* The places of the focus from left to right: the item with the focus, its field for a finger, its frame */
#define PLACES (VIDEO_DIGITS + 2u)
static const uint8_t places[PLACES][3] DATA = {
    {NUMBER_DIGIT, NUMBER_FIELD, NUMBER_FRAME},
    {NUMBER_DIGIT + 1, NUMBER_FIELD + 1, NUMBER_FRAME + 1},
    {NUMBER_DIGIT + 2, NUMBER_FIELD + 2, NUMBER_FRAME + 2},
    {NUMBER_DIGIT_4, NUMBER_FIELD_4, NUMBER_FRAME_4},
    {NUMBER_OK, NUMBER_OK, NUMBER_OK},
    {NUMBER_CANCEL, NUMBER_CANCEL, NUMBER_CANCEL},
};
#define PLACE_OK VIDEO_DIGITS

/* ---- the number ---- */

/* Canon numbers the sizes of a movie. One that is not known counts as Full HD: the line is kept as a part of the height, so only its name differs */
CODE uint32_t video_movie_lines(void)
{
    static const uint16_t lines[] DATA = {1080u, 720u, LINES_USUAL, 2160u, LINES_USUAL, 2160u, LINES_USUAL, LINES_USUAL, 4320u, 4320u, 4320u};
    const uint32_t settings = A.read(CANON_GUI_SETTINGS);
    if ((settings & 3u) || settings < RAM_FIRST || settings >= RAM_END - CANON_SETTING_MOVIE_SIZE - 4u) /* 0 for a while after the start */
        return LINES_USUAL;
    const uint32_t size = A.read(settings + CANON_SETTING_MOVIE_SIZE) & 0xFFu;
    return size < sizeof lines / sizeof *lines ? lines[size] : LINES_USUAL;
}

/* The numbers that can be chosen */
CODE static struct video_number numbers(void)
{
#if defined(R5_MARKERS) && R5_MARKERS
    if (S.of != VIDEO_NUMBER_OF_LINE)
        return video_marker_range(S.of);
#endif
    const uint32_t last = video_line_number(VIDEO_LINE_PARTS - 1u, S.lines);
    return (struct video_number){0, (int32_t)last, last & 1u ? 1u : 2u, 0u};
}

CODE static int32_t number_now(void)
{
#if defined(R5_MARKERS) && R5_MARKERS
    if (S.of != VIDEO_NUMBER_OF_LINE)
        return video_marker_chosen(S.of);
#endif
    return (int32_t)video_line_number(video_line(), S.lines);
}

CODE static void keep_number(void)
{
#if defined(R5_MARKERS) && R5_MARKERS
    if (S.of != VIDEO_NUMBER_OF_LINE) {
        video_marker_choose(S.of, S.number);
        return;
    }
#endif
    video_line_choose(video_line_part((uint32_t)S.number, S.lines));
}

CODE static uint32_t without_sign(int32_t number)
{
    return number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
}

CODE static void write_digits(uint32_t dialog)
{
    for (uint32_t n = 0u; n < VIDEO_DIGITS; ++n)
        video_page_number(dialog, places[n][0], DIGIT_VALUE, video_number_digit(without_sign(S.number), n));
#if defined(R5_MARKERS) && R5_MARKERS
    video_page_text(dialog, NUMBER_SIGN, LINE_OF_TEXT, numbers().point ? "." : S.number < 0 ? "-" : "");
#endif
}

CODE static void write_range(uint32_t dialog, const struct video_number *of)
{
    static const char before[] DATA = "Available Range : ";
    char words[sizeof before + 2u * VIDEO_NUMBER_BYTES];
    uint32_t at = 0u;
    for (; before[at]; ++at)
        ((volatile char *)words)[at] = before[at]; /* volatile: the image has no memcpy */
    at += video_number_words(of->lowest, of->point, words + at);
    words[at++] = '~';
    (void)video_number_words(of->highest, of->point, words + at);
    video_page_text(dialog, NUMBER_RANGE, LINE_OF_TEXT, words);
}

/* ---- the focus ---- */

/* The two arrows stand above and below the digit with the focus. On a button there are none. While touch is off in the camera only the pictures of the
 * arrows are seen, nearer to the digit. */
CODE static void arrows(uint32_t dialog)
{
    static const struct { uint8_t item, always; int8_t x; uint16_t y, y_alone; } parts[] DATA = {
        {NUMBER_UP_FIELD, 0u, -61, 88u, 0u},      {NUMBER_UP_PATCH, 0u, -19, 138u, 0u},     {NUMBER_UP_ARROW, 1u, 11, 159u, 184u},
        {NUMBER_DOWN_FIELD, 0u, -61, 280u, 0u},   {NUMBER_DOWN_PATCH, 0u, -19, 286u, 0u},   {NUMBER_DOWN_ARROW, 1u, 11, 307u, 282u},
    };
    const uint32_t touch = B.touch_is_on(), digit = S.focus < VIDEO_DIGITS, x = NUMBER_LEFT + NUMBER_STEP * S.focus;
    for (uint32_t i = 0u; i < sizeof parts / sizeof *parts; ++i)
        if (digit && (touch || parts[i].always))
            B.move(dialog, x + (uint32_t)parts[i].x, touch ? parts[i].y : parts[i].y_alone, parts[i].item);
    for (uint32_t i = 0u; i < sizeof parts / sizeof *parts; ++i)
        A.visible(dialog, parts[i].item, digit && (touch || parts[i].always));
    if (touch) {
        B.look(dialog, NUMBER_UP_PATCH, 1u);
        B.look(dialog, NUMBER_DOWN_PATCH, 1u);
    }
}

CODE static void focus(uint32_t page, uint32_t dialog, uint32_t place)
{
    S.focus = place;
    B.focus(page, places[place][0]);
    arrows(dialog);
}

/* ---- what Canon calls while the page is open ---- */

/* The page goes, inside one picture, and the one with the row stands there again */
CODE static uint32_t leave(uint32_t page, uint32_t keep)
{
    if (keep && S.number != S.before) /* an unchanged line keeps its exact place in the picture */
        keep_number();
    A.lock();
    A.hold();
    A.remove(page); /* calls number_end() */
    A.unlock();
    A.resume(); /* after it: while the lock is on this one does nothing */
    return USED;
}

CODE static void change(uint32_t dialog, uint32_t up)
{
    const struct video_number of = numbers();
    S.number = video_number_step(&of, S.number, S.focus, up);
    write_digits(dialog);
}

enum { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT, KEY_SET, KEY_NONE };
/* What a key means here. Up, down, right and left each come from the cross keys, the joystick and another button */
CODE static uint32_t key_of(uint32_t event)
{
    static const uint8_t numbers_of[4][3] DATA = {{0x0Eu, 0x15u, 0x26u}, {0x10u, 0x17u, 0x2Au}, {0x0Au, 0x19u, 0x28u}, {0x0Cu, 0x13u, 0x2Cu}};
    if (event == EVENT_SET || event == EVENT_STICK_PRESSED)
        return KEY_SET;
    const uint32_t dial = live_dial(event);
    if (dial != LIVE_DIAL_NONE) /* on a digit a step forward is one up, on a button it goes on */
        return (S.focus < VIDEO_DIGITS ? KEY_UP : KEY_RIGHT) + (dial == LIVE_DIAL_BACK);
    for (uint32_t key = KEY_UP; key <= KEY_LEFT; ++key)
        for (uint32_t i = 0u; i < 3u; ++i)
            if (event == EVENT_KEYS + numbers_of[key][i])
                return key;
    return KEY_NONE;
}

CODE static uint32_t key(uint32_t page, uint32_t dialog, uint32_t pressed)
{
    uint32_t to = S.focus;
    if (pressed == KEY_SET && S.focus >= PLACE_OK)
        return leave(page, S.focus == PLACE_OK);
    if (pressed == KEY_UP || pressed == KEY_DOWN) {
        if (S.focus < VIDEO_DIGITS)
            change(dialog, pressed == KEY_UP);
    } else {
        to = pressed == KEY_LEFT ? (to ? to : PLACES) - 1u : to + 1u < PLACES ? to + 1u : 0u;
        focus(page, dialog, to);
    }
    A.draw(dialog);
    return USED;
}

/* A finger is on an arrow. Its function says when the number changes: at once, and again and again while it is held */
CODE static void finger_on_arrow(uint32_t dialog, uint32_t up, uint32_t action)
{
    uint32_t *const state = S.touch[TOUCH_ARROW];
    const uint32_t does = B.arrow(state[5], action, state);
    if ((does == ARROW_PRESSED || does == ARROW_REPEATS) && S.focus < VIDEO_DIGITS)
        change(dialog, up);
    if (does == ARROW_PRESSED || does == ARROW_FREE)
        B.look(dialog, up ? NUMBER_UP_PATCH : NUMBER_DOWN_PATCH, does == ARROW_FREE);
    A.draw(dialog);
}

CODE static uint32_t finger(uint32_t page, uint32_t dialog, uint32_t item, uint32_t action)
{
    const uint32_t arrow = item == NUMBER_UP_FIELD || item == NUMBER_DOWN_FIELD;
    uint32_t place = 0u;
    while (!arrow && places[place][1] != item)
        ++place;
    uint32_t *const state = S.touch[arrow ? TOUCH_ARROW : place < VIDEO_DIGITS ? TOUCH_DIGIT : TOUCH_BUTTON];
    if (!(state[5] & 1u) || state[5] < ROM_START) /* touch was off in the camera when the page was opened */
        return USED;
    if (arrow) {
        finger_on_arrow(dialog, item == NUMBER_UP_FIELD, action);
        return USED;
    }
    const uint32_t does = B.finger(state[5], places[S.focus][1], item, action, state);
    if (place >= PLACE_OK)
        return does == TAPPED ? leave(page, place == PLACE_OK) : USED;
    if (does == TAKE_FOCUS) {
        focus(page, dialog, place);
        A.draw(dialog);
    }
    return USED;
}

/* 1: this event is the number of an item that a finger or SET can press */
CODE static uint32_t is_item(uint32_t event)
{
    for (uint32_t place = 0u; place < PLACES; ++place)
        if (event == places[place][1])
            return 1u;
    return event == NUMBER_UP_FIELD || event == NUMBER_DOWN_FIELD;
}

/* All that is not for a digit, a button or an arrow is for Canon: above all the end of the page, which Canon does with it */
CODE static uint32_t number_event(uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t dialog = video_page_dialog(VIDEO_PAGE_NUMBER), page = video_page_state.page[VIDEO_PAGE_NUMBER];
    if (!dialog)
        return NOT_OURS;
    video_page_colours();
    if (is_item(event)) {
        if (b)
            return finger(page, dialog, event, a);
        return event == NUMBER_OK || event == NUMBER_CANCEL ? leave(page, event == NUMBER_OK) : USED; /* SET on a button */
    }
    const uint32_t pressed = key_of(event);
    return pressed == KEY_NONE ? NOT_OURS : key(page, dialog, pressed);
}

CODE static void number_end(void)
{
    video_page_over(VIDEO_PAGE_NUMBER);
}

/* ---- opening ---- */

CODE static void write_frames(uint32_t page)
{
    for (uint32_t n = 0u; n < PLACES; ++n) {
        S.frames[n][0] = places[n][2];
        S.frames[n][1] = 0u;
        S.frames[n][2] = places[n][0];
        S.frames[n][3] = n < VIDEO_DIGITS;
    }
    B.frames(page, S.frames, PLACES); /* before the next one, which makes them ready. That one runs once only, or the frames get smaller again */
    A.touch_fields(page, 0, 0u);
}

/* Canon keeps the address of "targets" and of the states */
CODE static void fingers(uint32_t dialog)
{
    static const uint32_t kinds[TOUCH_KINDS] DATA = {16u, 9u, 0u}; /* Canon's numbers of digit, arrow and button; behind them, the group */
    static const struct video_page_touch targets[] DATA = {
        {NUMBER_FIELD, 16u, 0u}, {NUMBER_FIELD + 1, 16u, 0u}, {NUMBER_FIELD + 2, 16u, 0u}, {NUMBER_FIELD_4, 16u, 0u},
        {NUMBER_DOWN_FIELD, 9u, 1u}, {NUMBER_UP_FIELD, 9u, 1u}, {NUMBER_CANCEL, 0u, 2u}, {NUMBER_OK, 0u, 2u},
    };
    static const struct video_number_pair with_touch[] DATA = {
        {NUMBER_FIELD, 1u}, {NUMBER_FIELD + 1, 1u}, {NUMBER_FIELD + 2, 1u}, {NUMBER_FIELD_4, 1u}, {NUMBER_FRAME, 1u}, {NUMBER_FRAME + 1, 1u},
        {NUMBER_FRAME + 2, 1u}, {NUMBER_FRAME_4, 1u}, {NUMBER_DOWN_FIELD, 1u}, {NUMBER_DOWN_PATCH, 1u}, {NUMBER_DOWN_ARROW, 1u}, {NUMBER_UP_FIELD, 1u},
        {NUMBER_UP_PATCH, 1u}, {NUMBER_UP_ARROW, 1u},
    };
    const uint32_t touch = B.touch_is_on(), count = sizeof targets / sizeof *targets;
    for (uint32_t kind = 0u; kind < TOUCH_KINDS; ++kind) {
        for (uint32_t i = 0u; i < 6u; ++i)
            ((volatile uint32_t *)S.touch[kind])[i] = 0u; /* volatile: the image has no memset */
        if (touch)
            A.touch_state(dialog, kinds[kind], S.touch[kind], sizeof S.touch[kind], targets, count);
    }
    if (touch)
        A.touch_more(dialog, targets, count);
    B.only_touch(dialog, with_touch, sizeof with_touch / sizeof *with_touch); /* before the focus, which shows its frame again */
}

CODE void video_number_open(uint32_t number, const char *title)
{
    uint32_t dialog;
    const uint32_t page = video_page_make(VIDEO_PAGE_NUMBER, number_event, number_end, &dialog);
    if (!page)
        return;
    S.of = number;
    S.lines = video_movie_lines();
    const struct video_number of = numbers();
    const uint32_t largest = without_sign(of.lowest) > without_sign(of.highest) ? without_sign(of.lowest) : without_sign(of.highest);
    S.number = S.before = number_now();
    write_frames(page);
    A.title(page, CANON_TEXT_ID_BATTERY_INFO); /* it gives the title its form and colours; then our own words */
    video_page_title(page, title);
    fingers(dialog);
    focus(page, dialog, 0u);
    video_page_number(dialog, NUMBER_DIGIT, DIGIT_HIGHEST, video_number_digit(largest, 0u));
#if defined(R5_MARKERS) && R5_MARKERS
    B.move(dialog, of.point ? NUMBER_POINT_X : NUMBER_SIGN_X, NUMBER_SIGN_Y, NUMBER_SIGN);
#endif
    write_digits(dialog);
    write_range(dialog, &of);
    A.show(page);
}
