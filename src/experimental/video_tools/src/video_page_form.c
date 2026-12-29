/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The descriptions of R Mod's pages in Canon's menu (video_page.h).
 *
 * Canon has a page with two rows that open a list and two without. Its head, its window and a row of each kind are copied in the camera, from
 * Canon's own ROM, after a check of their form, so that this file holds none of them. Then each row gets its number, its place and the columns of
 * its value and its list. The words of the rows come later, when the page is open (video_page.c).
 *
 * A row is a head of 16 bytes and its properties one after the other: a word with number, form and length, then the value. */
#include "live_dialog.h"
#include "video_page.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define MODEL_ITEMS 4u /* of CANON_DIALOG_MENU_PAGE: two rows with a list, then two without */
#define ROM_START 0xE0000000u
#define ROM_BYTES 0x04000000u
#define HEAD_WORDS (VIDEO_FORM_HEAD_BYTES / 4u)
#define LIST_WORDS (VIDEO_FORM_LIST_BYTES / 4u)
#define PLAIN_WORDS (VIDEO_FORM_PLAIN_BYTES / 4u)
#define MODEL_BYTES (VIDEO_FORM_HEAD_BYTES + 2u * VIDEO_FORM_LIST_BYTES + VIDEO_FORM_PLAIN_BYTES) /* so much of Canon's page is read */
#define ROW_HEAD_WORDS 4u
#define ROW_HEIGHT 52u
#define ROW_HEIGHT_LEAST 38u
#define SCREEN_WIDTH 720u
#define WINDOW_BYTES 52u
#define KIND_LIST_ROW 7u
#define KIND_PLAIN_ROW 23u
#define PLAIN_ITEM 4u /* the first row without a list is the third one */
#define ONE 4u /* bytes of a value: one word, or two */
#define PAIR 8u
/* Properties of a row with a list */
#define VALUE_PLACE 0x1Fu /* {x, y} */
#define LIST_PLACE 0x23u  /* {x, y} */
#define LIST_SIZE 0x24u   /* {width, height} */
#define RIGHT_SPACE 0x26u
#define RIGHT_SPACE_OURS 38u
#define PLAIN_VALUE_PLACE 0x0Fu /* {x, y}, of a row without a list */
/* The tabs, side by side in the title line */
#define TAB_TOP 24u
#define TAB_HEIGHT 46u

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

CODE uint32_t video_row_height(uint32_t page)
{
    const uint32_t rows = video_pages[page].count;
#if VIDEO_HAS_MARKERS
    if (page >= VIDEO_PAGE_MARKERS) /* their lists of colours have eight values, and an open list needs the room of eight rows */
        return ROW_HEIGHT_LEAST;
#endif
    /* The page with "Menu Color" has the room for its list of seven values, also in an image where it has few rows */
    return rows <= 5u && page != VIDEO_PAGE_EXTENDED ? ROW_HEIGHT : rows <= 7u ? 44u : ROW_HEIGHT_LEAST;
}

CODE struct video_page_columns video_page_columns(uint32_t page)
{
    static const struct video_page_columns first DATA = {350u, 322u, 364u}, extended DATA = {326u, 298u, 388u}, others DATA = {414u, 390u, 296u};
#if VIDEO_HAS_MARKERS
    static const struct video_page_columns frames DATA = {424u, 420u, 266u};
    if (page == VIDEO_PAGE_FRAMES) /* long names */
        return frames;
    if (page >= VIDEO_PAGE_USER && page <= VIDEO_PAGE_USER_PLACE) /* long values */
        return extended;
#endif
    /* The pages with tabs have longer values than the others */
    return page == VIDEO_PAGE_FIRST ? first : page == VIDEO_PAGE_EXTENDED ? extended : others;
}

/* As wide as its name needs, with 4 between them. Together they fill the title line. */
CODE struct video_page_tab video_page_tab(uint32_t n)
{
    static const struct video_page_tab diagrams DATA = {26u, 354u}, others DATA = {384u, 310u};
    return n ? others : diagrams;
}

/* The word behind a property's head with the next property, or 0 when it does not fit into the row of so many words */
CODE static uint32_t next_property(const uint32_t *row, uint32_t at, uint32_t words)
{
    if (at >= words)
        return 0u;
    const uint32_t bytes = row[at] >> 24, next = at + 1u + bytes / 4u;
    return (bytes & 3u) || next > words ? 0u : next;
}

/* The value of this property in a row, as a place in it. 0: the row does not have it, or twice, or with a value of another length */
CODE static uint32_t property(const uint32_t *row, uint32_t number, uint32_t bytes, uint32_t words)
{
    uint32_t found = 0u;
    for (uint32_t at = ROW_HEAD_WORDS, left = row[0] >> 16; left; --left) {
        const uint32_t next = next_property(row, at, words);
        if (!next)
            return 0u;
        if ((row[at] >> 8 & 0xFFu) == number) {
            if (found || row[at] >> 24 != bytes)
                return 0u;
            found = at + 1u;
        }
        at = next;
    }
    return found;
}

/* 1: this row of Canon's page is the one that we know: kind, number, place, and all its properties fill it exactly */
CODE static uint32_t row_ok(const uint32_t *row, uint32_t kind, uint32_t item, uint32_t words)
{
    const uint32_t y = VIDEO_ROWS_TOP + (item - VIDEO_FIRST_ITEM) * ROW_HEIGHT;
    if ((row[0] & 0xFFFFu) != kind || row[1] != item || row[2] != y << 16 || row[3] != (SCREEN_WIDTH | ROW_HEIGHT << 16))
        return 0u;
    uint32_t end = ROW_HEAD_WORDS;
    for (uint32_t left = row[0] >> 16; left; --left)
        if (!(end = next_property(row, end, words)))
            return 0u;
    return end == words;
}

/* The head and the window of Canon's page: a whole screen with four items */
CODE static uint32_t head_ok(const uint32_t *head)
{
    return head[0] == 1u && head[1] == (1u | MODEL_ITEMS << 16) && !(head[2] >> 16) && (head[7] & 0xFFFFu) == WINDOW_BYTES;
}

CODE static void copy(uint32_t *to, uint32_t from, uint32_t words)
{
    for (uint32_t i = 0u; i < words; ++i)
        to[i] = word(from + 4u * i);
}

/* Writes a value of a property, the first of its words. 0: the row does not have it in this form */
CODE static uint32_t put(uint32_t *row, uint32_t number, uint32_t bytes, uint32_t words, uint32_t value)
{
    const uint32_t at = property(row, number, bytes, words);
    if (at)
        row[at] = value;
    return at;
}

/* A row with a list, from the first one of Canon's page. Returns its words, 0: the row is another one */
CODE static uint32_t list_row(uint32_t *to, uint32_t canon, const struct video_page_columns *columns)
{
    copy(to, canon + VIDEO_FORM_HEAD_BYTES, LIST_WORDS);
    return row_ok(to, KIND_LIST_ROW, VIDEO_FIRST_ITEM, LIST_WORDS) && put(to, VALUE_PLACE, PAIR, LIST_WORDS, columns->value) &&
                   put(to, LIST_PLACE, PAIR, LIST_WORDS, columns->list) && put(to, LIST_SIZE, PAIR, LIST_WORDS, columns->list_width) &&
                   put(to, RIGHT_SPACE, ONE, LIST_WORDS, RIGHT_SPACE_OURS)
               ? LIST_WORDS
               : 0u;
}

/* The same for a row without a list, from the third one */
CODE static uint32_t plain_row(uint32_t *to, uint32_t canon, const struct video_page_columns *columns)
{
    copy(to, canon + VIDEO_FORM_HEAD_BYTES + 2u * VIDEO_FORM_LIST_BYTES, PLAIN_WORDS);
    return row_ok(to, KIND_PLAIN_ROW, PLAIN_ITEM, PLAIN_WORDS) && put(to, PLAIN_VALUE_PLACE, PAIR, PLAIN_WORDS, columns->value) ? PLAIN_WORDS : 0u;
}

/* The two tabs, rows without a list in another place. Returns their words, 0: the row of Canon's is another one */
CODE static uint32_t tabs(uint32_t *to, uint32_t canon, const struct video_page_columns *columns, uint32_t *properties)
{
    for (uint32_t n = 0u; n < VIDEO_TABS; ++n, to += PLAIN_WORDS) {
        const struct video_page_tab tab = video_page_tab(n);
        if (!plain_row(to, canon, columns))
            return 0u;
        to[1] = VIDEO_TAB_ITEM + n;
        to[2] = tab.left | TAB_TOP << 16;
        to[3] = tab.width | TAB_HEIGHT << 16;
        *properties += to[0] >> 16;
    }
    return VIDEO_TABS * PLAIN_WORDS;
}

CODE uint32_t video_page_form(uint32_t page, uint32_t *out, uint32_t room)
{
    const uint32_t canon = CANON_DIALOGS + word(CANON_DIALOGS + 4u * CANON_DIALOG_MENU_PAGE), count = video_pages[page].count, height = video_row_height(page);
    const struct video_page_columns columns = video_page_columns(page);
    uint32_t at = HEAD_WORDS, properties = 0u, items = count;
    if ((canon & 3u) || canon - ROM_START > ROM_BYTES - MODEL_BYTES || room < HEAD_WORDS)
        return 0u;
    copy(out, canon, HEAD_WORDS);
    if (!head_ok(out))
        return 0u;
    for (uint32_t n = 0u; n < count; ++n) {
        uint32_t *const row = out + at;
        const uint32_t has_list = video_pages[page].rows[n].setting < VIDEO_OPENS;
        if (room - at < (has_list ? LIST_WORDS : PLAIN_WORDS))
            return 0u;
        const uint32_t words = has_list ? list_row(row, canon, &columns) : plain_row(row, canon, &columns);
        if (!words)
            return 0u;
        row[1] = VIDEO_FIRST_ITEM + n;
        row[2] = (VIDEO_ROWS_TOP + n * height) << 16;
        row[3] = SCREEN_WIDTH | height << 16;
        properties += row[0] >> 16;
        at += words;
    }
    if (VIDEO_HAS_TABS(page)) {
        const uint32_t words = room - at < VIDEO_TABS * PLAIN_WORDS ? 0u : tabs(out + at, canon, &columns, &properties);
        if (!words)
            return 0u;
        at += words;
        items += VIDEO_TABS;
    }
    out[1] = 1u | items << 16;
    out[2] = properties;
    return at;
}
