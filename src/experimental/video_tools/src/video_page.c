/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * R Mod's pages in Canon's menu: the entry, opening them, and what Canon calls while they are open (video_page.h).
 *
 * All of it but video_page_step() runs on Canon's task for its GUI, one call after the other. Canon can take a page away at any time, for
 * example when the shutter button is pressed. So each function that Canon calls asks first whether its page still has a dialog. */
#include "live_dialog.h"
#include "video_line.h"
#include "video_menu.h"
#include "video_number_page.h"
#include "video_page.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#include "root_native.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct video_page_state video_page_state;
#define S video_page_state
#define A video_page_api
_Static_assert(LIVE_VIDEO_PAGES == VIDEO_PAGES, "a place in the table for each page");
/* The descriptions, one behind the other. Two pages have tabs. There is room for all; video_page_form() looks all the same. */
#define FORMS_WORDS ((VIDEO_ROW_PAGES * VIDEO_FORM_HEAD_BYTES + NUMBER_FORM_BYTES + VIDEO_LIST_ROWS * VIDEO_FORM_LIST_BYTES + \
                      (VIDEO_PLAIN_ROWS + 2u * VIDEO_TABS) * VIDEO_FORM_PLAIN_BYTES) / 4u)
static uint32_t forms[FORMS_WORDS];
#ifdef OBSERVER_FIRMWARE
_Static_assert(sizeof(struct video_page_state) == 532u + 96u * VIDEO_ROW_PAGES + 16u * VIDEO_HAS_MARKERS, "tools/video_page.py page_bytes()");
#ifdef R5_QUICK_ROW
_Static_assert(sizeof(struct video_settings_state) == 232u, "tools/quick_row.py MENU_OBJECTS");
#else
_Static_assert(sizeof(struct video_settings_state) == 224u, "tools/video_page.py OBJECTS");
#endif
#endif

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
/* Ticks of the worker, 20 ms each */
#define SECOND 50u
#define TITLE "Assistance Functions"
#define ENTRY_NUMBER 0x7FFFFFFFu /* Canon leaves out the first bit too */
#define PAGE_IS_OPEN 0u          /* what an entry answers when it has opened a page */
/* Canon's groups of colours for title, rows and the field "MENU", in the order of the row "Menu Color": a menu function of the group, which stands in
 * CANON_MENU_COLOURS, and the number of its dark colour, on which the open tab stands. A Cinema EOS is orange; here that is the group of the Custom Functions. */
static const struct { uint32_t function, dark; } menu_colours[] DATA = {
    {0xAEu, 0x400000A9u}, /* orange: Clear all Custom Func. */
    {0x01u, 0x40000061u}, /* red: what Canon has when no function was started */
    {0x23u, 0x400000F9u}, /* magenta: AF method */
    {0x4Cu, 0x40000079u}, /* blue: Protect images */
    {0x56u, 0x400001D2u}, /* purple: Image transfer */
    {0x71u, 0x40000091u}, /* yellow: Battery info. */
    {0x86u, 0x400000C1u}, /* green: Menu display */
};
_Static_assert(sizeof menu_colours / sizeof *menu_colours == VIDEO_MENU_COLOURS, "one for each value of the setting");
#define COLOURS_OURS menu_colours[S.shade].function
/* Canon's events and the answers to them */
#define EVENT_ON_TOP 0x800u /* the page is the uppermost one again */
#define NOT_OURS 100u       /* the page goes on with its own work */
#define USED 101u           /* it was for us */
#define GOES_ON 102u        /* the page does nothing, the event goes on */
#define TAKEN 1u            /* why a list closes: a value was taken */
#define LIST_ANSWER 1u      /* after another answer the screen would stand still */
#define KIND_ROW 6u         /* touch: this field is a row */
/* The text of an item that is only a text, as the title of a page and the sentence on Canon's screen with a reason. The long numbers below belong
 * to rows only. */
#define PLAIN_TEXT 0x0000000Bu
#define TITLE_ITEM 3u
#define REASON_ITEM 4u
#define REASON_ONE 1u /* with these three Canon makes the state "cannot be used" */
#define REASON_KIND 30u
#define REASON_KIND_2 33u
/* Properties of a row with a list */
#define ROW_NAME 0x010C0D00u
#define ROW_VALUE_TEXT 0x011C7D00u /* + the number of the value */
#define ROW_ROOM 0x001D3100u       /* for how many values */
#define ROW_VALUES 0x001E2100u     /* how many there are */
#define ROW_VALUE 0x001F2200u      /* the one in use */
#define ROW_LIST_PLACE 0x050C2300u
#define ROW_PAGE_LINES 0x000C2700u
#define ROW_NO_SCROLL 0x0B0C6500u
#define ROW_SIZE_GREY 0x0C0C6700u /* one step smaller letters, so that names and values fit */
#define ROW_SIZE_USUAL 0x0C0C6B00u
#define ROW_SIZE_FOCUS 0x0C0C6F00u
#define ROW_SIZE_VALUE 0x0C1C8800u /* + the number of the value */
/* and of one without */
#define PLAIN_ROW_NAME 0x010C0B00u
#define PLAIN_ROW_VALUE 0x010C4300u
#define PLAIN_ROW_SIZE 0x0C0C3200u /* grey, usual, in focus, value: 0x400 from one to the next */
#define PLAIN_ROW_LEFT 0x000C0D00u /* free space left and right of the name */
#define PLAIN_ROW_RIGHT 0x000C1300u
#define PLAIN_ROW_FOCUS 0x030C0200u /* 0: the focus never comes here */
#define PLAIN_ROW_GROUND 0x090C1D00u /* the colour behind the name, and that of its letters */
#define PLAIN_ROW_LETTERS 0x090C1F00u
/* Canon's numbers of the colours of a tab. Open: white on the dark colour of the group. Closed: grey on black */
#define WHITE 0x40000118u
#define GREY 0x40000119u
#define BLACK 0x4000019Au
#define KIND_BUTTON 0u /* touch: this field is a button */
#define TAPPED 1u      /* the answer of its function: a finger came down on it and went up again */
#define ROM_START 0xE0000000u

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE static void native_write(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}
CODE static uint32_t native_ask(uint32_t function, uint32_t item, uint32_t action, uint32_t *state)
{
    return ((uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t *))(uintptr_t)function)(item, item, action, state);
}
const struct video_page_api video_page_api DATA = {
    native_read,
    native_write,
    native_ask,
    root_mod_active,
    (uint32_t(*)(uint32_t, video_page_event, void (*)(void)))CANON_PAGE_MAKE,
    (uint32_t(*)(uint32_t))CANON_PAGE_DIALOG,
    (void (*)(uint32_t, uint32_t))CANON_PAGE_TITLE,
    (void (*)(uint32_t, uint32_t))CANON_PAGE_MENU_FIELD,
    (void (*)(uint32_t, uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t, video_page_press))CANON_PAGE_TOUCH,
    (void (*)(uint32_t, const uint16_t *, uint32_t, uint32_t))CANON_PAGE_ROWS,
    (void (*)(uint32_t, const struct video_page_touch *, uint32_t))CANON_PAGE_TOUCH_FIELDS,
    (void (*)(uint32_t))CANON_PAGE_SHOW,
    (void (*)(uint32_t))CANON_PAGE_REMOVE,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_PAGE_ROW_EVENT,
    (void (*)(uint32_t))CANON_PAGE_LIST_OPENS,
    (void (*)(uint32_t))CANON_PAGE_LIST_CLOSES,
    (void (*)(uint32_t, uint32_t (*)(void), uint32_t (*)(uint32_t), const struct video_page_list *, uint32_t))CANON_DIALOG_LISTS,
    (void (*)(uint32_t, uint32_t, const void *, uint32_t, uint32_t))CANON_DIALOG_SET,
    (void (*)(uint32_t, uint32_t, const void **, uint16_t *, uint32_t))CANON_DIALOG_GET,
    (void (*)(uint32_t, uint16_t *))CANON_DIALOG_FOCUS,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_DIALOG_LIST_VALUE,
    (void (*)(uint32_t))CANON_DIALOG_DRAW,
    (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DIALOG_LIST_GREY,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_DIALOG_ITEM_VISIBLE,
    (uint32_t(*)(uint32_t))CANON_PAGE_TITLE_DIALOG,
    (void (*)(uint32_t *, uint32_t, uint32_t, uint32_t))CANON_REASON_MAKE,
    (void (*)(uint32_t, uint32_t, uint32_t *))CANON_REASON_OPEN,
    (void (*)(uint32_t, uint32_t, uint32_t *, uint32_t, const struct video_page_touch *, uint32_t))CANON_TOUCH_STATE,
    (void (*)(uint32_t, const struct video_page_touch *, uint32_t))CANON_TOUCH_FIELDS,
    (void (*)(void))CANON_DRAWING_LOCK,
    (void (*)(void))CANON_DRAWING_HOLD,
    (void (*)(void))CANON_DRAWING_UNLOCK,
    (void (*)(void))CANON_DRAWING_RESUME,
};
#endif

/* When one of our pages goes, Canon's menu behind it is the uppermost one for a moment and writes its own group, the red one: also between our two tabs. A
 * new page would then be red, and so would the row in focus, which takes its colour at each step. So our group is written again before each page is made and
 * before Canon does anything with a key or a finger. What Canon has written is what it gets back at the end. */
CODE void video_page_colours(void)
{
    const uint32_t now = A.read(CANON_MENU_COLOURS);
    if (!S.colour_ours || now == COLOURS_OURS)
        return;
    S.colour = now;
    A.write(CANON_MENU_COLOURS, COLOURS_OURS);
}

/* 1: this dialog was made from the description of this page */
CODE static uint32_t says_ours(uint32_t n, uint32_t dialog)
{
    return A.read(dialog + LIVE_DIALOG_NUMBER) == live_table_number(LIVE_VIDEO_PAGE + n);
}

/* The dialog of this page of ours, or 0: the page is gone. Canon can give the number of a page that went without a word to a page of its own. So a
 * dialog that had our number when it was made must still have it. */
CODE uint32_t video_page_dialog(uint32_t n)
{
    const uint32_t dialog = S.page[n] ? A.dialog(S.page[n]) : 0u;
    return dialog && (!S.sure[n] || says_ours(n, dialog)) ? dialog : 0u;
}

CODE static uint32_t has_list(const struct video_row *row)
{
    return row->setting < VIDEO_OPENS;
}

/* What this row means now: the pages of a user marker are the same for all three */
CODE static uint32_t meaning(const struct video_row *row)
{
#if VIDEO_HAS_MARKERS
    return video_row_for(row->setting, S.user);
#else
    return row->setting;
#endif
}

CODE void video_page_number(uint32_t dialog, uint32_t item, uint32_t property, uint32_t value)
{
    A.set(dialog, property, &value, sizeof value, item);
}

CODE static void set_step(uint32_t dialog, uint32_t item, uint32_t property)
{
    const int8_t smaller = -1;
    A.set(dialog, property, &smaller, sizeof smaller, item);
}

CODE void video_page_text(uint32_t dialog, uint32_t item, uint32_t property, const char *text)
{
    uint32_t bytes = 1u; /* and the zero at its end */
    while (text[bytes - 1u])
        ++bytes;
    A.set(dialog, property, text, bytes, item);
}

/* ---- the rows ---- */

/* The open list begins at its row, but ends with the last row of the page at the latest: below them is Canon's field "MENU". A list that is
 * longer than the page begins with the first row. */
CODE static uint32_t list_top(uint32_t page, uint32_t n, uint32_t values)
{
    const uint32_t count = video_pages[page].count, last = values < count ? count - values : 0u;
    return VIDEO_ROWS_TOP + (n < last ? n : last) * video_row_height(page);
}

CODE static void fill_list_row(uint32_t dialog, uint32_t page, uint32_t n)
{
    const struct video_row *row = &video_pages[page].rows[n];
    const uint32_t item = VIDEO_FIRST_ITEM + n, values = video_setting_most(meaning(row)), count = video_pages[page].count;
    const uint32_t place[2] = {video_page_columns(page).list, list_top(page, n, values)};
    video_page_text(dialog, item, ROW_NAME, row->name);
    video_page_number(dialog, item, ROW_ROOM, values); /* before the texts: Canon keeps no text behind this number */
    video_page_number(dialog, item, ROW_VALUES, values);
    for (uint32_t i = 0u; i < values; ++i) {
        video_page_text(dialog, item, ROW_VALUE_TEXT + i, row->values[i]);
        set_step(dialog, item, ROW_SIZE_VALUE + i);
    }
    A.set(dialog, ROW_LIST_PLACE, place, sizeof place, item);
    video_page_number(dialog, item, ROW_PAGE_LINES, values > count ? values : count); /* what the open list has to clear away behind itself */
    set_step(dialog, item, ROW_SIZE_GREY);
    set_step(dialog, item, ROW_SIZE_USUAL);
    set_step(dialog, item, ROW_SIZE_FOCUS);
    const uint8_t yes = 1u;
    A.set(dialog, ROW_NO_SCROLL, &yes, sizeof yes, item);
}

/* It has no list. Some have a value: write_values() */
CODE static void fill_plain_row(uint32_t dialog, uint32_t page, uint32_t n)
{
    const uint32_t item = VIDEO_FIRST_ITEM + n;
    video_page_text(dialog, item, PLAIN_ROW_NAME, video_pages[page].rows[n].name);
    video_page_text(dialog, item, PLAIN_ROW_VALUE, "");
    for (uint32_t i = 0u; i < 4u; ++i)
        set_step(dialog, item, PLAIN_ROW_SIZE + 0x400u * i);
}

/* Name, values and form of all rows, before the page is shown: else the words of Canon's own page would be seen for a moment */
CODE static void fill_rows(uint32_t dialog, uint32_t page)
{
    for (uint32_t n = 0u; n < video_pages[page].count; ++n)
        (has_list(&video_pages[page].rows[n]) ? fill_list_row : fill_plain_row)(dialog, page, n);
}

/* A row with a number, or with one of many values. While it has no effect it says nothing, so there are dashes, and the row is grey */
CODE static void write_or_grey(uint32_t dialog, uint32_t item, uint32_t setting, const char *words)
{
    const uint32_t grey = video_row_grey(setting) != 0;
    video_page_text(dialog, item, PLAIN_ROW_VALUE, grey ? "---" : words);
    A.grey(dialog, item, 0u, grey);
}

CODE static void write_plain_value(uint32_t dialog, uint32_t item, const struct video_row *row)
{
    const uint32_t setting = meaning(row);
    char words[VIDEO_NUMBER_BYTES];
    if (setting == VIDEO_NUMBER) {
        (void)video_number_text(video_line_number(video_line(), video_movie_lines()), words);
        write_or_grey(dialog, item, setting, words);
    }
#if VIDEO_HAS_MARKERS
    if (VIDEO_KIND(setting) == VIDEO_TYPED) {
        (void)video_number_words(video_marker_chosen(setting - VIDEO_TYPED), video_marker_range(setting - VIDEO_TYPED).point, words);
        write_or_grey(dialog, item, setting, words);
    }
    const uint32_t shown = video_row_shows(setting);
    if (shown != VIDEO_NOTHING)
        write_or_grey(dialog, item, setting, row->values[video_setting_chosen(shown)]);
#endif
}

#if VIDEO_HAS_MARKERS
/* The page with the values of a long list: six of them, the one in use with a word beside it */
CODE static void write_choices(uint32_t dialog)
{
    const uint32_t now = video_setting_chosen(video_row_shows(meaning(S.choices)));
    for (uint32_t i = 0u; i < VIDEO_CHOICES; ++i) {
        video_page_text(dialog, VIDEO_FIRST_ITEM + i, PLAIN_ROW_NAME, S.choices->values[S.first_choice + i]);
        video_page_text(dialog, VIDEO_FIRST_ITEM + i, PLAIN_ROW_VALUE, S.first_choice + i == now ? "Selected" : "");
    }
}

/* The six values that begin with this one. The last six are full too: some of them are those of the page before */
CODE static void show_from(uint32_t first)
{
    const uint32_t values = video_setting_most(video_row_shows(meaning(S.choices)));
    S.first_choice = first >= values ? 0u : first + VIDEO_CHOICES <= values ? first : values - VIDEO_CHOICES;
}
#endif

/* The value in use of each list, how many can be chosen, and whether the row has an effect now. Never while a list is open: that would change the
 * open list. A grey row counts no values, so the value goes in before. */
CODE static void write_values(uint32_t dialog, uint32_t page)
{
    for (uint32_t n = 0u; n < video_pages[page].count; ++n) {
        const struct video_row *row = &video_pages[page].rows[n];
        const uint32_t setting = meaning(row);
        if (!has_list(row)) {
            write_plain_value(dialog, VIDEO_FIRST_ITEM + n, row);
            continue;
        }
        A.grey(dialog, VIDEO_FIRST_ITEM + n, video_setting_values(setting), 0u);
        A.value(dialog, VIDEO_FIRST_ITEM + n, video_setting_chosen(setting));
        if (video_row_grey(setting))
            A.grey(dialog, VIDEO_FIRST_ITEM + n, 0u, 1u);
    }
}

/* The row behind an item of Canon's dialog, or 0 */
CODE static const struct video_row *row_of(uint32_t page, uint32_t item)
{
    return item - VIDEO_FIRST_ITEM < video_pages[page].count ? &video_pages[page].rows[item - VIDEO_FIRST_ITEM] : 0;
}

/* Canon says of a list only that it closes. Its row is the one with the focus, and the row has the new value already. */
CODE static void take_value(uint32_t dialog, uint32_t page)
{
    uint16_t item = 0u, bytes = 0u;
    const void *value = 0;
    A.focus(dialog, &item);
    const struct video_row *row = row_of(page, item);
    if (!row || !has_list(row))
        return;
    A.get(dialog, ROW_VALUE, &value, &bytes, item);
    if (value && bytes == sizeof(uint32_t))
        video_setting_choose(meaning(row), *(const uint32_t *)value);
}

/* ---- why a row is grey ----
 * Canon has a screen for it: a title, a sentence, and OK. It closes it by itself. */
CODE void video_page_title(uint32_t page, const char *words)
{
    const uint32_t title = A.title_dialog(page);
    if (!title)
        return;
    video_page_text(title, TITLE_ITEM, PLAIN_TEXT, words);
    A.draw(title);
}

CODE static void say_why(const char *name, const char *why)
{
    static const uint8_t others[] DATA = {2u, 3u, 5u, 6u}; /* Canon's sentences on this screen */
    for (uint32_t i = 0u; i < sizeof S.reason / sizeof *S.reason; ++i)
        ((volatile uint32_t *)S.reason)[i] = 0u; /* volatile: the image has no memset */
    A.reason_make(S.reason, REASON_ONE, REASON_KIND, REASON_KIND_2);
    A.reason_open(CANON_TEXT_ID_BATTERY_INFO, 0u, S.reason);
    const uint32_t page = A.read(CANON_REASON_PAGE), dialog = page && !(page & 1u) ? A.dialog(page) : 0u;
    if (!dialog)
        return; /* it did not open, and the row stays as it is */
    video_page_title(page, name);
    video_page_text(dialog, REASON_ITEM, PLAIN_TEXT, why);
    for (uint32_t i = 0u; i < sizeof others; ++i)
        A.visible(dialog, others[i], 0u);
    A.draw(dialog);
}

/* ---- what Canon calls while a page is open ---- */

CODE static uint32_t open_page(uint32_t n);
CODE static void change_tab(uint32_t from, uint32_t to);

/* 1: Canon's function says that a finger tapped this tab. Without touch in the camera there is none. */
CODE static uint32_t tab_tapped(uint32_t item, uint32_t action)
{
    const uint32_t function = S.tab_touch[5];
    return (function & 1u) && function >= ROM_START && A.ask(function, item, action, S.tab_touch) == TAPPED;
}

/* 1: another page of ours lies above this one with tabs. One that went without a word does not count, or the tabs would stand still for good */
CODE static uint32_t is_covered(uint32_t n)
{
    for (uint32_t other = 0u; other < VIDEO_PAGES; ++other)
        if (other != n && video_page_dialog(other))
            return 1u;
    return 0u;
}

/* A dial at the top or a finger, on a page with tabs: the main dial and quick control dial 2 do the same, the dial on the rear stays Canon's for the rows.
 * At the last tab a dial does nothing, and the focus stays where it is. While a list is open the keys belong to the list. Under another page nothing is
 * for the tabs: they change by taking their page away, and Canon allows that for the uppermost one only. */
CODE static uint32_t tab_event(uint32_t n, uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t tab = event - VIDEO_TAB_ITEM, dial = event & ~1u;
    uint32_t to = n;
    if (S.list_open || is_covered(n))
        return NOT_OURS;
    if (dial == LIVE_DIAL_MAIN || dial == LIVE_DIAL_TOP)
        to = live_dial(event) == LIVE_DIAL_FORWARD ? VIDEO_PAGE_EXTENDED : VIDEO_PAGE_FIRST;
    else if (tab < VIDEO_TABS)
        to = b && tab_tapped(event, a) ? (tab ? VIDEO_PAGE_EXTENDED : VIDEO_PAGE_FIRST) : n;
    else
        return NOT_OURS;
    if (to != n)
        change_tab(n, to);
    return USED;
}

#if VIDEO_HAS_MARKERS
/* A value of the long list was taken: its page goes, inside one picture, and the one with the row stands there again. Only now: page_press() runs inside a
 * function of Canon's that still needs the page. */
CODE static uint32_t choices_go(uint32_t answer)
{
    if (!S.chosen || !video_page_dialog(VIDEO_PAGE_CHOICES))
        return answer;
    S.chosen = 0u;
    A.lock();
    A.hold();
    A.remove(S.page[VIDEO_PAGE_CHOICES]); /* calls video_page_over() */
    A.unlock();
    A.resume(); /* after it: while the lock is on this one does nothing */
    return USED;
}
#endif

CODE static uint32_t page_event(uint32_t n, uint32_t event, uint32_t a, uint32_t b)
{
    const uint32_t dialog = video_page_dialog(n);
    if (!dialog)
        return NOT_OURS;
    video_page_colours();
    if (row_of(n, event)) { /* SET or a finger on a row: Canon opens its list, or calls page_press() */
        const uint32_t answer = A.row_event(S.page[n], event, a, b);
#if VIDEO_HAS_MARKERS
        if (n == VIDEO_PAGE_CHOICES)
            return choices_go(answer);
#endif
        return answer;
    }
    if (event != EVENT_ON_TOP)
        return VIDEO_HAS_TABS(n) ? tab_event(n, event, a, b) : NOT_OURS;
    if (!S.list_open) {
        write_values(dialog, n);
        A.draw(dialog);
    }
    return GOES_ON;
}

#ifdef R5_QUICK_ROW
/* "Reset Position": both diagrams go back to the side of their row Position. This row says so, and is away when the page opens the next time. */
CODE static void reset_places(uint32_t dialog, uint32_t item)
{
    video_place_choose(0u, 0u);
    video_place_choose(1u, 0u);
    video_page_text(dialog, item, PLAIN_ROW_VALUE, "Done");
    A.draw(dialog);
}
#endif

#if VIDEO_HAS_MARKERS
/* On the page with the values of a long list: one was taken, or the next ones are to be seen */
CODE static void press_choice(uint32_t dialog, uint32_t place)
{
    if (place < VIDEO_CHOICES) {
        video_setting_choose(video_row_shows(meaning(S.choices)), S.first_choice + place);
        S.chosen = 1u;
        return;
    }
    const uint32_t values = video_setting_most(video_row_shows(meaning(S.choices)));
    show_from(S.first_choice + VIDEO_CHOICES >= values ? 0u : S.first_choice + VIDEO_CHOICES);
    write_choices(dialog);
    A.draw(dialog);
}

/* It opens where the value in use stands */
CODE static void open_choices(const struct video_row *row)
{
    S.choices = row;
    S.chosen = 0u;
    const uint32_t now = video_setting_chosen(video_row_shows(meaning(row)));
    uint32_t first = 0u;
    while (first + VIDEO_CHOICES <= now)
        first += VIDEO_CHOICES;
    show_from(first);
    (void)open_page(VIDEO_PAGE_CHOICES);
}
#endif

/* A row that opens something else than a list. When that page cannot be made, this one stays */
CODE static void open_row(const struct video_row *row)
{
    const uint32_t setting = meaning(row);
    if (setting == VIDEO_NUMBER) {
        video_number_open(VIDEO_NUMBER_OF_LINE, row->name);
        return;
    }
#if VIDEO_HAS_MARKERS
    if (VIDEO_KIND(setting) == VIDEO_TYPED) {
        video_number_open(setting - VIDEO_TYPED, row->name);
        return;
    }
    if (VIDEO_KIND(setting) == VIDEO_LONG) {
        open_choices(row);
        return;
    }
    if (VIDEO_KIND(setting) == VIDEO_USER) {
        S.user = setting - VIDEO_USER;
        (void)open_page(VIDEO_PAGE_USER);
        return;
    }
#endif
    (void)open_page(setting - VIDEO_OPENS);
}

/* A row without a list, or a grey one */
CODE static void page_press(uint32_t n, uint32_t item)
{
    const struct video_row *row = row_of(n, item);
    const uint32_t dialog = video_page_dialog(n);
    if (!row || !dialog)
        return;
    video_page_colours();
#ifdef R5_QUICK_ROW
    if (row->setting == VIDEO_RESETS) {
        reset_places(dialog, item);
        return;
    }
#endif
#if VIDEO_HAS_MARKERS
    if (n == VIDEO_PAGE_CHOICES) {
        press_choice(dialog, row->setting - VIDEO_CHOICE);
        return;
    }
#endif
    const char *why = video_row_grey(meaning(row));
    if (why)
        say_why(row->name, why);
    else if (!has_list(row))
        open_row(row);
}

/* Canon locks the drawing around the next two and draws once after them */
CODE static uint32_t list_opens(uint32_t n)
{
    if (video_page_dialog(n)) {
        video_page_colours();
        S.list_open = n + 1u;
        A.list_opens(S.page[n]); /* hides the field "MENU": all keys are the list's now */
    }
    return LIST_ANSWER;
}

/* The list of this page is not open any more. A late call for a page that is gone says nothing about the list of another one. */
CODE static void list_over(uint32_t n)
{
    if (S.list_open == n + 1u)
        S.list_open = 0u;
}

CODE static uint32_t list_closes(uint32_t n, uint32_t reason)
{
    const uint32_t dialog = video_page_dialog(n);
    list_over(n);
    if (dialog) {
        video_page_colours();
        if (reason == TAKEN)
            take_value(dialog, n); /* before the values are written, or the old one would go over the new one */
        write_values(dialog, n);
        A.list_closes(S.page[n]); /* for each reason: without it the page stays without its field "MENU" */
    }
    return LIST_ANSWER;
}

/* The colours are Canon's again, but only if ours are still there: Canon can have written its own number since. With "Red" both have the number 1. Then
 * the older one of Canon's comes back, until Canon's menu writes 1 again, as it does each time it is the uppermost one. */
CODE static void colours_back(void)
{
    if (S.colour_ours && A.read(CANON_MENU_COLOURS) == COLOURS_OURS)
        A.write(CANON_MENU_COLOURS, S.colour);
    S.colour_ours = 0u;
}

/* Whoever closes a page, Canon calls this first. The colours belong to all pages, so they go with the lowest one, unless the other tab follows. */
CODE void video_page_over(uint32_t n)
{
    S.page[n] = 0u;
    list_over(n);
    if (VIDEO_HAS_TABS(n) && !S.changing)
        colours_back();
}

/* Canon's calls do not say which page they mean, so each page has functions of its own that pass them on */
#define CALLS_OF(n)                                                                                                                              \
    CODE static uint32_t event_##n(uint32_t event, uint32_t a, uint32_t b) { return page_event(n, event, a, b); }                                \
    CODE static void end_##n(void) { video_page_over(n); }                                                                                              \
    CODE static void press_##n(uint32_t item, uint32_t b) { (void)b; page_press(n, item); }                                                      \
    CODE static uint32_t opens_##n(void) { return list_opens(n); }                                                                               \
    CODE static uint32_t closes_##n(uint32_t reason) { return list_closes(n, reason); }
CALLS_OF(0)
CALLS_OF(1)
CALLS_OF(2)
CALLS_OF(3)
CALLS_OF(4)
#if LIVE_VIDEO_PAGES > 6
CALLS_OF(5)
#endif
#if LIVE_VIDEO_PAGES > 7
CALLS_OF(6)
#endif
#if LIVE_VIDEO_PAGES > 8
CALLS_OF(7)
CALLS_OF(8)
CALLS_OF(9)
CALLS_OF(10)
CALLS_OF(11)
CALLS_OF(12)
#endif
#if LIVE_VIDEO_PAGES > 14
CALLS_OF(13)
#endif
#if LIVE_VIDEO_PAGES > 15
CALLS_OF(14)
#endif
#define ENTRY_OF(n) {event_##n, end_##n, press_##n, opens_##n, closes_##n}
static const struct {
    video_page_event event;
    void (*end)(void);
    video_page_press press;
    uint32_t (*opens)(void);
    uint32_t (*closes)(uint32_t reason);
} calls[] DATA = {
    ENTRY_OF(0), ENTRY_OF(1), ENTRY_OF(2), ENTRY_OF(3), ENTRY_OF(4),
#if LIVE_VIDEO_PAGES > 6
    ENTRY_OF(5),
#endif
#if LIVE_VIDEO_PAGES > 7
    ENTRY_OF(6),
#endif
#if LIVE_VIDEO_PAGES > 8
    ENTRY_OF(7), ENTRY_OF(8), ENTRY_OF(9), ENTRY_OF(10), ENTRY_OF(11), ENTRY_OF(12),
#endif
#if LIVE_VIDEO_PAGES > 14
    ENTRY_OF(13),
#endif
#if LIVE_VIDEO_PAGES > 15
    ENTRY_OF(14),
#endif
};
_Static_assert(sizeof calls / sizeof *calls == VIDEO_ROW_PAGES, "functions for each page with rows");

/* ---- opening ---- */

/* Pages that still count as open go away, the uppermost first. Those that Canon took without a word are only forgotten: their numbers are
 * Canon's again. So is one of which nobody can say whether it is ours. */
CODE static void old_pages_away(void)
{
    const uint32_t ours = video_page_open();
    for (uint32_t n = VIDEO_PAGES; n-- > 0u;) {
        if (ours && S.sure[n] && video_page_dialog(n))
            A.remove(S.page[n]); /* calls video_page_over() */
        video_page_over(n);
    }
}

CODE static void colours_ours(void)
{
    S.colour = A.read(CANON_MENU_COLOURS);
    S.colour_ours = 1u;
    S.shade = video_setting_chosen(VIDEO_SET_MENU_COLOUR);
    A.write(CANON_MENU_COLOURS, COLOURS_OURS);
}

/* How many rows of this page there are now. "Reset Position" is hidden when there is nothing to put back. */
CODE static uint32_t rows_now(uint32_t n, uint32_t dialog)
{
    const uint32_t count = video_pages[n].count;
#ifdef R5_QUICK_ROW
    if (video_pages[n].rows[count - 1u].setting == VIDEO_RESETS && !video_place(0u) && !video_place(1u)) {
        A.visible(dialog, VIDEO_FIRST_ITEM + count - 1u, 0u);
        return count - 1u;
    }
#else
    (void)dialog;
#endif
    return count;
}

CODE static void touch_and_rows(uint32_t n, uint32_t page, uint32_t count)
{
    static const uint16_t items[VIDEO_ROWS_MOST] DATA = {2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u};
    static const struct video_page_touch fields[VIDEO_ROWS_MOST] DATA = {
        {2u, KIND_ROW, 0u}, {3u, KIND_ROW, 0u}, {4u, KIND_ROW, 0u}, {5u, KIND_ROW, 0u},
        {6u, KIND_ROW, 0u}, {7u, KIND_ROW, 0u}, {8u, KIND_ROW, 0u}, {9u, KIND_ROW, 0u},
    };
    _Static_assert(VIDEO_FIRST_ITEM == 2u && VIDEO_ROWS_MOST == 8u, "the items of the rows");
    for (uint32_t i = 0u; i < sizeof S.touch[n] / sizeof *S.touch[n]; ++i)
        ((volatile uint32_t *)S.touch[n])[i] = 0u; /* volatile: the image has no memset */
    A.touch(page, S.touch[n], KIND_ROW, 0u, 0u, 0u, calls[n].press);
    A.rows(page, items, count, 0u);
    A.touch_fields(page, fields, count); /* the last of the three: it uses "touch" and puts the focus on the first row */
}

/* Tells Canon who hears when a list of this page opens and closes */
CODE static void name_lists(uint32_t n, uint32_t dialog)
{
    uint32_t count = 0u;
    for (uint32_t i = 0u; i < video_pages[n].count; ++i)
        if (has_list(&video_pages[n].rows[i]))
            S.lists[n][count++] = (struct video_page_list){VIDEO_FIRST_ITEM + i, 2u};
    A.lists(dialog, calls[n].opens, calls[n].closes, S.lists[n], count);
}

/* Names and colours of the tabs, and then their fields for a finger: the fields of the rows, which come before this, set all colours anew. Canon adds
 * the new fields to those of the rows. */
CODE static void write_tabs(uint32_t n, uint32_t dialog)
{
    static const struct video_page_touch targets[VIDEO_TABS] DATA = {{VIDEO_TAB_ITEM, KIND_BUTTON, 0u}, {VIDEO_TAB_ITEM + 1u, KIND_BUTTON, 0u}};
    for (uint32_t tab = 0u; tab < VIDEO_TABS; ++tab) {
        const uint32_t item = VIDEO_TAB_ITEM + tab, page = tab ? VIDEO_PAGE_EXTENDED : VIDEO_PAGE_FIRST;
        video_page_text(dialog, item, PLAIN_ROW_NAME, tab ? video_pages[page].title : TITLE);
        video_page_text(dialog, item, PLAIN_ROW_VALUE, "");
        for (uint32_t i = 0u; i < 4u; ++i)
            set_step(dialog, item, PLAIN_ROW_SIZE + 0x400u * i);
        video_page_number(dialog, item, PLAIN_ROW_LEFT, VIDEO_TAB_SPACE);
        video_page_number(dialog, item, PLAIN_ROW_RIGHT, 0u);
        video_page_number(dialog, item, PLAIN_ROW_FOCUS, 0u);
        video_page_number(dialog, item, PLAIN_ROW_GROUND, page == n ? menu_colours[S.shade].dark : BLACK);
        video_page_number(dialog, item, PLAIN_ROW_LETTERS, page == n ? WHITE : GREY);
    }
    for (uint32_t i = 0u; i < sizeof S.tab_touch / sizeof *S.tab_touch; ++i)
        ((volatile uint32_t *)S.tab_touch)[i] = 0u; /* volatile: the image has no memset */
    A.touch_state(dialog, KIND_BUTTON, S.tab_touch, sizeof S.tab_touch, targets, VIDEO_TABS);
    A.touch_more(dialog, targets, VIDEO_TABS);
}

/* 1: Canon finds our descriptions. Until then the entry is Canon's, with its own name and its own page. */
CODE static uint32_t ready(void)
{
    return S.ready && live_table_in_use();
}

/* Makes a page that is not seen yet. 0: Canon made none, and what was on the screen stays */
CODE uint32_t video_page_make(uint32_t n, video_page_event event, void (*end)(void), uint32_t *dialog)
{
    if (!ready()) /* right before the call: with an unknown number Canon makes an empty page and says nothing */
        return 0u;
    video_page_colours();
    const uint32_t page = A.make(live_table_number(LIVE_VIDEO_PAGE + n), event, end);
    *dialog = page && !(page & 1u) ? A.dialog(page) : 0u;
    if (!*dialog)
        return 0u;
    S.sure[n] = says_ours(n, *dialog);
    S.page[n] = page;
    return page;
}

CODE static const char *title_of(uint32_t n)
{
#if VIDEO_HAS_MARKERS
    if (n == VIDEO_PAGE_USER)
        return video_pages[VIDEO_PAGE_USERS].rows[S.user].name;
    if (n == VIDEO_PAGE_CHOICES)
        return S.choices->name;
#endif
    return VIDEO_HAS_TABS(n) ? "" : video_pages[n].title; /* the tabs stand in its place */
}

/* Makes a page with rows and shows it. 0: as above */
CODE static uint32_t open_page(uint32_t n)
{
    uint32_t dialog;
    const uint32_t page = video_page_make(n, calls[n].event, calls[n].end, &dialog);
    if (!page)
        return 0u;
    A.title(page, CANON_TEXT_ID_BATTERY_INFO); /* Canon asks video_menu_text() for it */
    video_page_title(page, title_of(n)); /* after it: the title has its form and its colours now */
    A.menu_field(page, 0u);
    touch_and_rows(n, page, rows_now(n, dialog));
    fill_rows(dialog, n);
    write_values(dialog, n);
#if VIDEO_HAS_MARKERS
    if (n == VIDEO_PAGE_CHOICES)
        write_choices(dialog);
#endif
    name_lists(n, dialog);
    if (VIDEO_HAS_TABS(n))
        write_tabs(n, dialog);
    A.show(page);
    return 1u;
}

/* From one page with tabs to the other, inside one picture: else Canon's menu behind them would be seen for a moment. When Canon does not make the new
 * page, the old one comes back, and when it refuses that too, the user is in Canon's menu. "entering" says to the worker that a page is open all the
 * time, so the values of the rows stay where they are. */
CODE static void change_tab(uint32_t from, uint32_t to)
{
    if (!S.sure[from] || !video_page_dialog(from)) /* it could be a page of Canon's by now, and this one takes it away. Such a page has no second tab */
        return;
    S.entering = S.changing = 1u;
    BARRIER();
    A.lock();
    A.hold();
    A.remove(S.page[from]); /* calls video_page_over() */
    video_page_over(from);
    video_page_colours(); /* first with the old group, or it would count as one that Canon has written */
    S.shade = video_setting_chosen(VIDEO_SET_MENU_COLOUR); /* the row for it stands on one of these two pages */
    if (S.colour_ours)
        A.write(CANON_MENU_COLOURS, COLOURS_OURS);
    const uint32_t opened = open_page(to) || open_page(from);
    S.changing = 0u;
    if (!opened)
        colours_back();
    A.unlock();
    A.resume(); /* after it: while the lock is on this one does nothing */
    BARRIER();
    S.entering = 0u;
}

CODE static uint32_t open_anew(void)
{
    old_pages_away();
    if (!ready())
        return VIDEO_NOT_STARTED;
    S.opened = S.opened + 1u;
    BARRIER();      /* so that a page that was lost before does not count for this one */
    colours_ours(); /* title and rows take their colours while the page is made */
    if (open_page(VIDEO_PAGE_FIRST))
        return PAGE_IS_OPEN;
    colours_back();
    return VIDEO_NOT_STARTED;
}

/* Canon calls it when the entry is chosen. The worker may be putting the values of the file in their places just now, a matter of a few
 * instructions. Each side says first what it does and then looks at the other (video_settings_file.c), so at least one of them sees it. This one
 * cannot wait: nothing opens, and the next SET does. */
CODE static uint32_t open_first(void)
{
    S.entering = 1u;
    BARRIER();
    const uint32_t opened = video_settings_state.moving ? VIDEO_NOT_STARTED : open_anew();
    BARRIER(); /* the numbers of the pages before this word */
    S.entering = 0u;
    return opened;
}

#ifndef OBSERVER_FIRMWARE
uint32_t (*const video_page_host_open)(void) = open_first;
#endif
#ifdef R5_QUICK_ROW
CODE void video_page_from_row(void)
{
    (void)open_first();
}
#endif

/* ---- the entry, from video_menu_hook.S ---- */

/* A page that went without video_page_over() has left our colours. Canon's menu comes back with the next two calls, on the task that may write them. */
CODE static void colours_of_lost_page(void)
{
    if (S.colour_ours && S.lost == S.opened)
        colours_back();
}

CODE const char *video_menu_text(uint32_t text)
{
    static const char title[] DATA = TITLE;
    colours_of_lost_page();
    return text == CANON_TEXT_ID_BATTERY_INFO && ready() ? title : 0;
}

/* Canon looks up here what an entry starts: its number, three words with conditions, and the function. Ours has no condition. */
CODE uint32_t video_menu_record(uint32_t entry, uint32_t *record)
{
    colours_of_lost_page();
    if ((entry & ENTRY_NUMBER) != CANON_MENU_ENTRY_BATTERY_INFO || !ready())
        return 0u;
    record[0] = entry & ENTRY_NUMBER;
    record[1] = record[2] = record[3] = 0u;
    record[4] = (uint32_t)(uintptr_t)open_first;
    return 1u;
}

/* ---- the worker ---- */

CODE uint32_t video_page_open(void)
{
    uint32_t open = 0u;
    for (uint32_t n = 0u; n < VIDEO_PAGES; ++n)
        open |= S.page[n];
    return open && S.lost != S.opened;
}

CODE uint32_t video_page_busy(void)
{
    const uint32_t entering = S.entering;
    BARRIER(); /* in this order: open_first() writes the numbers of the pages, then this word */
    return entering || video_page_open();
}

/* The descriptions are written once, before their numbers lead to them in Canon's table, and never again: Canon can read them at any time while a
 * page is open */
CODE static void describe(void)
{
    uint32_t at[VIDEO_PAGES + 1u];
    at[0] = 0u;
    for (uint32_t n = 0u; n < VIDEO_PAGES; ++n) {
        const uint32_t room = FORMS_WORDS - at[n];
        const uint32_t words = n < VIDEO_ROW_PAGES ? video_page_form(n, forms + at[n], room) : video_number_form(forms + at[n], room);
        if (!words)
            return; /* the entry stays Canon's, and the next look tries again */
        at[n + 1u] = at[n] + words;
    }
    for (uint32_t n = 0u; n < VIDEO_PAGES; ++n)
        live_table_put(LIVE_VIDEO_PAGE + n, forms + at[n]);
    S.ready = 1u;
}

/* Normally Canon calls video_page_over(). If a page went without it, the live picture says so: it is not there while a page is open. */
CODE static void watch_lost(void)
{
    S.live = video_page_open() && !A.read(CANON_GUI_MODE) ? S.live + 1u : 0u;
    if (S.live >= SECOND)
        S.lost = S.opened;
}

CODE void video_page_step(void)
{
    if (!A.active())
        return; /* the boot checks refused the mod */
    watch_lost();
    if (video_page_open())
        (void)live_table_ready(); /* Canon has to find their numbers at any time, at a change of the language too (live_table.c) */
    if (S.look) {
        --S.look;
        return;
    }
    S.look = SECOND;
    if (live_table_ready() && !S.ready) /* the table goes in again when Canon has set it back; "ready" stays */
        describe();
}
