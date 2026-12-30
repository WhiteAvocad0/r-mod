/* SPDX-License-Identifier: GPL-2.0-or-later */
/* --calm-edges: "Calm Edges" as the fourth line of Canon's list [Digital IS] in the menu, right below Enhanced (calm_edges_choice.h).
 *
 * All four lines are visible at once. How many rows a list shows, and which functions read and set its value, stands in Canon's table of lists in
 * the ROM. Canon looks there by the place of the open list: table + 48 * place, in 32 bits, and all its readers do that and nothing else with it.
 * So there is a place that leads to a copy of the record in our memory: 48 is 16 * 3, and 0xAAAAAAAB times 3 is 1 in 32 bits. Canon sets the place
 * anew each time a list opens, and to 0 when the window closes, so nothing has to be taken back.
 *
 * Below four rows is room for two lines of help. In seven languages Canon's help has three: there Canon's 3 rows stay and the list scrolls. */
#include "calm_edges_choice.h"

#define THIS_LIST 8u    /* number of the list, and by chance also its place in both of Canon's tables */
#define LINE_WORDS 5u   /* text, symbol, value, "may it be chosen", help */
#define CANON_LINES 3u
#define CANON_ROWS 3u   /* visible at once */
#define ROWS 4u
#define LINE(i) (CANON_LIST_LINES + 4u * LINE_WORDS * (i))
#define LIST_COUNT (CANON_LIST_STATE + 0xCu) /* how many lines the open list has */
#define AT_VALUE 8u
#define AT_HELP 16u
#define RECORD_WORDS 12u /* of one list in Canon's table; its rows, and its functions: */
#define RECORD_ROWS 2u
#define RECORD_GET 7u
#define RECORD_SET 8u
#define HELP_THIRD 0x1582u /* number of the third line of the help */
#define HELP_ROOM 2u
#define TEXT_PROPERTY 0x010C4300u /* the text of an item in a dialog */
#define ROW_VALUE_ITEM 11u        /* the value in the row [Digital IS] */
#define MENU 0x2003u              /* CANON_GUI_MODE */

/* What all places in the menu need */
CODE static struct ce_no ground_ask(void)
{
    const struct ce_no no = ce_caller_ask();
    if (no.why)
        return no;
    const uint32_t mode = CE_READ(CANON_GUI_MODE);
    return mode == MENU ? ce_text_ask() : (struct ce_no){CE_NO_MODE, mode};
}

CODE static uint32_t ground_ok(enum ce_place place)
{
    const struct ce_no no = ground_ask();
    if (no.why)
        ce_refuse(place, no);
    return !no.why;
}

/* ---- a list opens ---- */
/* Is it Off, On, Enhanced, word for word, and does the window use the copy that we know? In photo mode Canon leaves Enhanced out: then there is no
 * line of ours */
CODE static struct ce_no lines_ask(uint32_t lines, uint32_t count)
{
    const uint32_t copied = CE_READ(LIST_COUNT);
    if (lines != CANON_LIST_LINES)
        return (struct ce_no){CE_NO_COPY, lines};
    if (count != CANON_LINES || copied != CANON_LINES)
        return (struct ce_no){CE_NO_LINES, copied << 16 | (count & 0xFFFFu)};
    const uint32_t sum = ce_sum(CANON_LIST_LINES, CANON_LINES * LINE_WORDS);
    return sum == CE_LINES_SUM ? ground_ask() : (struct ce_no){CE_NO_WORDS, sum};
}

/* Is there room for all of Canon's help below four rows? Asked by the language alone, also when no help is shown now: the switch of the lens can be
 * moved while the window is open, and the number of rows must not change then */
CODE static struct ce_no help_room_ask(void)
{
    const uint32_t text = ce_choice_api.letters(HELP_THIRD);
    if (!ce_letters_ok(text))
        return (struct ce_no){CE_NO_ROOM, text};
    const uint32_t first = ce_letters_read(text);
    return first & 0xFFu ? (struct ce_no){CE_NO_ROOM, first} : CE_YES;
}

CODE static uint32_t record_place(void) { return (ce_own.record - CANON_LISTS) / 16u * 0xAAAAAAABu; }
CODE static uint32_t record_reached(void) { return CANON_LISTS + 4u * RECORD_WORDS * record_place() == ce_own.record; }

/* Canon's record with three words of ours, and Canon is sent there */
CODE static void record_put(uint32_t rows)
{
    for (uint32_t i = 0u; i < RECORD_WORDS; ++i)
        CE_WRITE(ce_own.record + 4u * i, CE_READ(CANON_LISTS + 4u * (RECORD_WORDS * THIS_LIST + i)));
    CE_WRITE(ce_own.record + 4u * RECORD_ROWS, rows);
    CE_WRITE(ce_own.record + 4u * RECORD_GET, ce_own.get);
    CE_WRITE(ce_own.record + 4u * RECORD_SET, ce_own.set);
    CE_BARRIER(); /* it is complete before Canon can find it */
    CE_WRITE(CANON_LIST_PLACE + 4u, record_place());
}

CODE static void line_write(uint32_t *count)
{
    for (uint32_t i = 0u; i < LINE_WORDS; ++i) /* as the line of Enhanced: grey or left out exactly when that is, and with the same help */
        CE_WRITE(LINE(CANON_LINES) + 4u * i, CE_READ(LINE(CANON_LINES - 1u) + 4u * i));
    CE_WRITE(LINE(CANON_LINES), CE_TEXT);
    CE_WRITE(LINE(CANON_LINES) + AT_VALUE, CE_OWN);
    *count = CANON_LINES + 1u;
    CE_WRITE(LIST_COUNT, CANON_LINES + 1u);
}

CODE static void line_add(const uint32_t *lines, uint32_t *count)
{
    if (CE_READ(CANON_LIST_PLACE + 4u) != THIS_LIST || CE_READ(CANON_LIST_PLACE + 8u) != THIS_LIST || !record_reached())
        return;
    struct ce_no no = lines_ask(*lines, *count);
    if (!no.why)
        no = ce_text_put();
    uint32_t rows = CANON_ROWS;
    if (no.why) {
        ce_refuse(CE_AT_LIST, no);
    } else {
        line_write(count);
        if (!help_room_ask().why) {
            rows = ROWS;
            for (uint32_t i = 1u; i <= CANON_LINES; ++i) /* On, Enhanced and ours have the help; never more than two lines of it now */
                CE_WRITE(LINE(i) + AT_HELP, ce_own.help);
        }
    }
    record_put(rows); /* also with Canon's lines alone: who chooses one of them switches Calm Edges off */
}

CODE uint32_t ce_list_lines_entry(uint32_t *lines, uint32_t *count)
{
    (void)ce_list_lines_original(lines, count);
    line_add(lines, count);
    return *count; /* as Canon's own function leaves it */
}

/* A third line would be written into the title of the window */
CODE void ce_list_help_entry(uint32_t *numbers, uint32_t *texts, uint32_t *count)
{
    ce_choice_api.help(numbers, texts, count);
    if (*count > HELP_ROOM)
        *count = HELP_ROOM; /* it is empty: help_room_ask() */
}

/* ---- the open list reads and sets its value ---- */
/* Canon clears its copy when the window closes */
CODE static uint32_t line_there(void) { return CE_READ(LIST_COUNT) == CANON_LINES + 1u && CE_READ(LINE(CANON_LINES) + AT_VALUE) == CE_OWN; }

CODE uint32_t ce_list_get_entry(void)
{
    const uint32_t canon = ce_choice_api.get();
    return canon == CE_CANONS_ENHANCED && line_there() && ce_choice_read() && ground_ok(CE_AT_GET) ? CE_OWN : canon;
}

/* "from": where Canon goes on. Only SET or a tap is a choice. In some of its modes Canon sets the value also on the way to a line */
CODE static uint32_t value_set(uint32_t value, uint32_t from)
{
    const uint32_t own = value == CE_OWN;
    if (!own && value > CE_CANONS_ENHANCED) { /* no line has such a number: Canon does not get it, and the window closes */
        ce_refuse(CE_AT_SET, (struct ce_no){CE_NO_VALUE, value});
        return 0u;
    }
    uint32_t fine = ground_ok(CE_AT_SET);
    if (own && fine && !line_there()) { /* a choice from a window that is gone */
        ce_refuse(CE_AT_SET, (struct ce_no){CE_NO_LINES, CE_READ(LIST_COUNT) << 16});
        fine = 0u;
    }
    if ((from | 1u) == CANON_LIST_CHOSEN) {
        ce_choice_set(own && fine); /* what we could not check is not switched on */
        ce_shown_forget();
    }
    return ce_choice_api.set(own ? CE_CANONS_ENHANCED : value);
}

CODE uint32_t ce_list_set_entry(uint32_t value) { return value_set(value, (uint32_t)(uintptr_t)__builtin_return_address(0)); }
#ifndef OBSERVER_FIRMWARE
uint32_t ce_host_value_set(uint32_t value, uint32_t from) { return value_set(value, from); }
#endif

/* ---- the row [Digital IS] of the menu page ---- */
CODE void ce_list_row_entry(uint32_t value)
{
    ce_list_row_original(value);
    if (value != CE_CANONS_ENHANCED || !ce_choice_read())
        return;
    const uint32_t dialog = CE_READ(CANON_IS_PAGE), closed = CE_READ(CANON_IS_PAGE + 4u);
    if (closed || !ce_ram_ok(dialog, 4u)) { /* closed: as Canon asks before it writes */
        ce_refuse(CE_AT_ROW, (struct ce_no){CE_NO_PAGE, closed ? closed : dialog});
        return;
    }
    if (!ground_ok(CE_AT_ROW))
        return;
    const struct ce_no no = ce_text_put();
    if (no.why)
        ce_refuse(CE_AT_ROW, no); /* Canon's Enhanced stays in the row */
    else
        ce_choice_api.text(dialog, TEXT_PROPERTY, CE_TEXT, ROW_VALUE_ITEM);
}
