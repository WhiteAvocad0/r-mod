/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_PAGE_H
#define R5_VIDEO_PAGE_H
#include <stdint.h>
#include "video_page_canon.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Opt-in --video-menu: pages of R Mod's in Canon's menu, where the video tools are set with the keys, dials and touch of the camera.
 *
 * The entry "Battery info." of the Setup menu is called "Assistance Functions" and opens the page. Canon's own page behind it, the health of the
 * battery, cannot be opened while this image runs. Most rows are lists: SET opens one in its place, SET takes a value, MENU leaves the old one.
 * Some rows open a page of their own, and MENU comes back from there. A row that has no effect now is grey, and SET on it says
 * why. A row is there only when its tool is in the image. The words are English in every language of the menu.
 *
 * Two pages stand side by side, each with the names of both as tabs in its title line: the diagrams, and all else. The main dial and
 * quick control dial 2 go to the right or left one, and so does a finger on a tab.
 *
 * Canon's own code draws the page, moves the focus, opens the lists and closes the page. R Mod describes it, as Canon describes its own pages,
 * and is called when something is chosen. No table of Canon's menu is changed.
 *
 *   video_menu_hook.S       two hooks: Canon asks for a text of its menu, and Canon asks what an entry starts
 *   video_page.c            the entry, opening the page, and what Canon calls while it is open; on Canon's GUI task
 *   video_page_form.c       the description of the page, made once in the camera from the rows of a page of Canon's
 *   video_rows.c            the rows: their words, and which setting they change
 *   video_number_page.c     the page for a number of four digits (video_number_page.h)
 *   video_settings.c        the values, video_marker_numbers.c the numbers of the markers, video_settings_file.c their file on the card
 *   live_table.c            the table in which Canon finds the description */

/* ---- the pages and their rows (video_rows.c) ---- */
#if defined(R5_MARKERS) && R5_MARKERS
#define VIDEO_HAS_MARKERS 1
#else
#define VIDEO_HAS_MARKERS 0
#endif
enum {
    VIDEO_PAGE_FIRST, VIDEO_PAGE_WAVEFORM, VIDEO_PAGE_VECTOR, VIDEO_PAGE_EXTENDED, VIDEO_PAGE_TRACE,
#ifdef R5_QUICK_ROW
    VIDEO_PAGE_TOUCH, /* buttons and touch over the live picture */
#endif
#ifdef R5_FALSE_COLOR
    VIDEO_PAGE_FALSE_COLOR,
#endif
#if VIDEO_HAS_MARKERS
    VIDEO_PAGE_MARKERS, VIDEO_PAGE_CENTER, VIDEO_PAGE_FRAMES, VIDEO_PAGE_USERS,
    VIDEO_PAGE_USER, VIDEO_PAGE_USER_SIZE, VIDEO_PAGE_USER_PLACE, /* the same three for each of the user markers */
    VIDEO_PAGE_CHOICES, /* the values of a row that has more than a list can show */
#endif
    VIDEO_PAGE_NUMBER, VIDEO_PAGES
};
#define VIDEO_ROW_PAGES VIDEO_PAGE_NUMBER /* those before it have rows; that one is made by video_number_page.c */
#define VIDEO_HAS_TABS(page) ((page) == VIDEO_PAGE_FIRST || (page) == VIDEO_PAGE_EXTENDED)
#define VIDEO_TABS 2u
#define VIDEO_TAB_ITEM 10u    /* of the first tab, behind all possible rows */
#define VIDEO_ROWS_MOST 8u    /* a page or a list with more would run into the field "MENU" */
#define VIDEO_WORDS_BYTES 24u /* of a name or a value, with the zero at its end */
#define VIDEO_OPENS 0x100u    /* + a page: the row opens it. Else the row is a list */
#define VIDEO_NUMBER 0x1FFu   /* SET opens the page for the line of the picture; the row shows its number */
#define VIDEO_TYPED 0x300u    /* + enum video_marker_number: the same for a number of the markers */
#define VIDEO_LONG 0x400u     /* + a setting with more values than a list has: SET opens a page with them */
#define VIDEO_USER 0x500u     /* + 0 to 2: the pages of this user marker */
#define VIDEO_CHOICE 0x600u   /* + a place on that page with the values */
#define VIDEO_KIND(setting) ((setting) & 0xF00u)
#define VIDEO_KIND_OPENS 0x100u
#define VIDEO_RESETS 0x200u   /* SET puts the diagrams back that a finger has moved. The last row of a page, and there only while one stands somewhere else */
struct video_row {
    uint32_t setting; /* enum video_setting, or one of the kinds above */
    char name[VIDEO_WORDS_BYTES];
    const char (*values)[VIDEO_WORDS_BYTES]; /* as many as video_setting_most() says. Of a row that opens a page: those of the value that it shows, or 0 */
};
struct video_page_rows {
    char title[VIDEO_WORDS_BYTES]; /* empty: the name of the entry */
    const struct video_row *rows;
    uint32_t count;
};
extern const struct video_page_rows video_pages[VIDEO_ROW_PAGES];
#define VIDEO_CHOICES 6u /* values on the page of a long list. The row behind them goes on to the next ones */
/* How many rows all pages have, with a list and without one */
#ifdef R5_FALSE_COLOR_KEY
#define VIDEO_KEY_ROWS 1u
#else
#define VIDEO_KEY_ROWS 0u
#endif
#ifdef R5_QUICK_ROW
#define VIDEO_TOUCH_LISTS 3u
#define VIDEO_TOUCH_ROWS 2u /* the one that opens their page, and Reset Position */
#else
#define VIDEO_TOUCH_LISTS 0u
#define VIDEO_TOUCH_ROWS 0u
#endif
#ifdef R5_FALSE_COLOR
#define VIDEO_LIST_ROWS (21u + VIDEO_TOUCH_LISTS + 2u + VIDEO_KEY_ROWS + 11u * VIDEO_HAS_MARKERS)
#define VIDEO_PLAIN_ROWS (4u + VIDEO_TOUCH_ROWS + 1u + 30u * VIDEO_HAS_MARKERS)
#else
#define VIDEO_LIST_ROWS (21u + VIDEO_TOUCH_LISTS + 11u * VIDEO_HAS_MARKERS)
#define VIDEO_PLAIN_ROWS (4u + VIDEO_TOUCH_ROWS + 30u * VIDEO_HAS_MARKERS)
#endif
/* The rows of user marker 1 stand for 2 and 3 too. This gives what a row means for "user", 0 to 2, and it is what the next two take */
uint32_t video_row_for(uint32_t setting, uint32_t user);
const char *video_row_grey(uint32_t setting); /* why this row has no effect now, or 0. On Canon's GUI task */
#define VIDEO_NOTHING UINT32_MAX
uint32_t video_row_shows(uint32_t setting); /* of a row without a list: the setting whose value it shows, or VIDEO_NOTHING */

/* ---- the descriptions (video_page_form.c) ----
 * Places count from the upper left in 720 x 480 steps. */
#define VIDEO_FIRST_ITEM 2u /* the number of the first row in Canon's description */
#define VIDEO_ROWS_TOP 92u  /* of the first row */
struct video_page_columns { uint32_t value, list, list_width; }; /* where the values of the rows and the open lists stand */
#define VIDEO_FORM_HEAD_BYTES 76u
#define VIDEO_FORM_LIST_BYTES 156u /* a row with a list in Canon's page */
#define VIDEO_FORM_PLAIN_BYTES 68u /* a row without one */
uint32_t video_row_height(uint32_t page); /* from row to row */
struct video_page_columns video_page_columns(uint32_t page);
struct video_page_tab { uint32_t left, width; };
#define VIDEO_TAB_SPACE 16u /* left of the name in a tab, and none at its right. In a row of Canon's there is so much that the longer name was cut */
struct video_page_tab video_page_tab(uint32_t n); /* of the tab 0 or 1 */
/* Writes the description of a page with rows. Returns its words, or 0: Canon's page is not as we know it, or there is no room. Then there is none. */
uint32_t video_page_form(uint32_t page, uint32_t *out, uint32_t room);

/* ---- the page (video_page.c) ---- */
struct video_page_state {
    /* Canon's GUI task */
    volatile uint32_t page[VIDEO_PAGES]; /* Canon's numbers of the open pages, 0: not open. The first one is below the others */
    volatile uint32_t opened; /* how often the first one was opened */
    uint32_t sure[VIDEO_PAGES]; /* 1: the dialog of this page had our number where we look for it, when it was made */
    volatile uint32_t entering; /* 1: the first page is being opened */
    uint32_t list_open;       /* 1 + the page with an open list, whose rows must not be written; 0: none */
    uint32_t colour;          /* what CANON_MENU_COLOURS held before ours */
    uint32_t colour_ours;     /* 1: ours is in, and "colour" is to be put back */
    uint32_t shade;           /* the colours of all our pages now, as in menu_colours of video_page.c. Another choice counts from the next tab on */
    uint32_t changing;        /* 1: one of the two pages with tabs goes and the other one comes, so the colours stay */
    /* What Canon reads for as long as a page is open */
    uint32_t touch[VIDEO_ROW_PAGES][6];
    uint32_t tab_touch[6];    /* for the tabs of the one that is open. The last word: Canon's function that says what a finger means, 0: none */
    struct video_page_list lists[VIDEO_ROW_PAGES][VIDEO_ROWS_MOST];
    uint32_t reason[114];     /* Canon's state of the screen that says why a row is grey */
#if VIDEO_HAS_MARKERS
    uint32_t user;                   /* 0 to 2: whose pages are open */
    const struct video_row *choices; /* the row whose values stand on the page of a long list */
    uint32_t first_choice, chosen;   /* the first value there; 1: one was taken, so the page goes */
#endif
    /* worker */
    volatile uint32_t lost;   /* "opened" of a page that went without a word */
    uint32_t live;            /* ticks with a live picture while a page counts as open */
    uint32_t look;            /* ticks until the next look at the table */
    volatile uint32_t ready;  /* 1: the descriptions are written, once for all */
};
extern struct video_page_state video_page_state;

/* For the page with a number, on Canon's GUI task */
uint32_t video_page_make(uint32_t n, video_page_event event, void (*end)(void), uint32_t *dialog); /* Canon's number of the new page, 0: none was made */
uint32_t video_page_dialog(uint32_t n); /* 0: the page is gone */
void video_page_colours(void);          /* our colours again, when Canon has written its own group while a page of ours is open */
void video_page_over(uint32_t n);       /* Canon has closed it */
void video_page_title(uint32_t page, const char *words);
void video_page_text(uint32_t dialog, uint32_t item, uint32_t property, const char *text);
void video_page_number(uint32_t dialog, uint32_t item, uint32_t property, uint32_t value);

uint32_t video_page_open(void); /* 1: a page is open; on each task */
uint32_t video_page_busy(void); /* 1: a page is open, or is being opened; worker */
#ifdef R5_QUICK_ROW
void video_page_from_row(void); /* Canon's GUI task, while Canon's menu stands: opens the first page, as its entry does (quick_menu.c) */
#endif
#endif
