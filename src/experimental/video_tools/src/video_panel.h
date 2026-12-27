/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_PANEL_H
#define R5_VIDEO_PANEL_H
#include <stdint.h>
#include "live_dialog.h"
#include "video_page.h"
/* Declarations, no hardware.
 * Part of --quick-row: the settings of the video tools while a clip is recorded. Canon opens no menu then, so the pages of the menu stand as a panel
 * over the live picture. The button Menu of the quick row opens it in a clip; without one that button opens Canon's menu as before.
 *
 * The panel has no list of its own: it shows video_pages[] (video_rows.c) with the same names, values and reasons, so a new row of the menu is in
 * the panel too. Behind the rows of the first page stands Extended Settings, which is a tab in the menu.
 *
 *   a list of up to three values   a tap or SET takes the next value
 *   a longer list                  opens as lines, with a mark at the value in use; a tap or SET takes one and goes back
 *   a page                         opens; Back goes to the page before
 *   a grey row                     shows for two seconds why it has no effect now, in its own place
 *   Select Line                    closes the panel and opens the row of the quick row that moves the line
 *   Reset Position                 puts the diagrams back; the row is there only while one was moved
 *   any other row                  needs a page of Canon's menu, so the panel says that this is set before the clip: a number of the framing lines, and
 *                                  the user markers, whose page stands for all three of them
 *
 *   video_panel_lines.c  which line stands where, and its words
 *   video_panel_go.c     what a key or a finger does: the way through the pages. It changes no setting, it says what is to be done
 *   video_panel.c        the panel as a row of the quick row: its side, its place for the finger, and what it shows now
 *
 * The quick row (quick_row.c) has the dialog, and the panel is one more picture of it. So all ways out are those of the row: the panel closes with its X, with
 * the button of the row, by itself after 8 seconds without an input, and half a second after the live picture of a movie went away. A key that is held
 * then gets its release first. On the rear screen only fingers on the panel are ours, and all keys stay with Canon. */

/* Places in 720 x 480 steps on the rear screen, 720 x 540 in the viewfinder. The panel is a head and up to VIDEO_PANEL_LINES lines, each of them
 * VIDEO_PANEL_PITCH high. It stands between Canon's touch fields and above the sound level on the rear screen,
 * between Canon's columns of signs in the viewfinder. */
#define VIDEO_PANEL_LINES 5u
#define VIDEO_PANEL_WIDTH 344u
#define VIDEO_PANEL_PITCH 40u
#define VIDEO_PANEL_LEFT 4u    /* rear screen: at the left, at the right, and its upper edge. Multiples of 4 for the finger (quick_touch.c) */
#define VIDEO_PANEL_RIGHT 248u
#define VIDEO_PANEL_TOP 72u
#define VIDEO_PANEL_FINDER_LEFT 46u
#define VIDEO_PANEL_FINDER_RIGHT 332u
#define VIDEO_PANEL_FINDER_TOP 92u

/* ---- the lines (video_panel_lines.c) ---- */
/* Ground, five buttons with their labels in the head, five rows with two texts each. One row can show a reason instead. */
#define VIDEO_PANEL_ITEMS 26u
#define VIDEO_PANEL_RESOURCE_BYTES 2512u
#define VIDEO_PANEL_REASON_LETTERS 40u /* the most in each of the two lines of a reason, */
#define VIDEO_PANEL_REASON_MOST 64u    /* and in both */
#define VIDEO_PANEL_HEAD 31u /* of "focus": Back, or on the first page the X */
struct video_panel_view {    /* all that the picture of the panel depends on, but for the values of the settings */
    uint32_t page;           /* VIDEO_PAGE_... */
    uint32_t list;           /* 1 + the row whose values are the lines, 0: the lines are the rows of the page */
    uint32_t first;          /* the first line that is shown */
    uint32_t focus;          /* the line that SET takes, or VIDEO_PANEL_HEAD */
    uint32_t note;           /* 1 + the row that shows why it is grey, 0: none */
    uint32_t right;          /* 1: it stands at the right */
    uint32_t solid;          /* 1: a diagram can lie under it, so nothing shines through. In the viewfinder always */
    uint32_t finder;         /* 1: in the viewfinder */
    uint32_t number;         /* of the line of Select Line, from the top */
};
#define VIDEO_PANEL_WORD 0x80000000u /* in each such word, and in no other second word of a view of the quick row */
#define VIDEO_PANEL_MARKS 0x00FF8000u /* "focus" and "note": they change no place of a line */
/* One word for all but "finder" and "number": page 6 bits, list 4, first 5, focus 5, note 4, right 1, solid 1, from bit 0 on; bit 31 is always 1 */
uint32_t video_panel_word(const struct video_panel_view *view);
void video_panel_from_word(uint32_t word, struct video_panel_view *view); /* leaves "finder" and "number" as they are */

const struct video_row *video_panel_row(uint32_t page, uint32_t n); /* 0: there is none */
uint32_t video_panel_setting(const struct video_row *row);          /* the setting whose values it lists, or VIDEO_NOTHING */
uint32_t video_panel_rows(uint32_t page);                           /* how many, as they are now */
uint32_t video_panel_count(const struct video_panel_view *view);    /* of the lines: values that can be chosen now, or rows */
const char *video_panel_reason(const struct video_row *row);        /* why it has no effect now, or 0 */
/* What lies at this point, counted from the upper left corner of the panel */
enum { VIDEO_PANEL_NOTHING, VIDEO_PANEL_BACK, VIDEO_PANEL_UP, VIDEO_PANEL_DOWN, VIDEO_PANEL_CLOSE, VIDEO_PANEL_LINE /* + n: the n-th line that is shown */ };
uint32_t video_panel_at(const struct video_panel_view *view, uint32_t x, uint32_t y);
uint32_t video_panel_x(const struct video_panel_view *view); /* its left and upper edge, in the steps of its display */
uint32_t video_panel_y(const struct video_panel_view *view);
uint32_t video_panel_height(const struct video_panel_view *view); /* with the head */
/* The items for live_dialog_write(). "words" is room for words that stand nowhere else; it has to stay until the dialog is written */
struct video_panel_words { char upper[VIDEO_PANEL_REASON_LETTERS + 1u], number[8]; };
uint32_t video_panel_items(const struct video_panel_view *view, struct video_panel_words *words, struct live_dialog_item *out);

/* ---- the way through the pages (video_panel_go.c) ---- */
#define VIDEO_PANEL_DEPTH 6u /* pages one behind the other */
struct video_panel_way {
    uint32_t page, list, first, focus, note; /* as in the view */
    uint32_t depth;
    struct { uint8_t page, focus; } before[VIDEO_PANEL_DEPTH];
    uint32_t setting, value; /* for VIDEO_PANEL_CHOOSES */
};
enum video_panel_does {
    VIDEO_PANEL_GOES_ON,    /* nothing to do but to draw it anew */
    VIDEO_PANEL_CHOOSES,    /* "setting" gets "value" */
    VIDEO_PANEL_RESETS,     /* both diagrams go back to their side */
    VIDEO_PANEL_OPENS_LINE, /* the panel closes, and the row for the line of Select Line opens */
    VIDEO_PANEL_CLOSES
};
void video_panel_begin(struct video_panel_way *way);                             /* the first page, with the focus on its first row */
uint32_t video_panel_press(struct video_panel_way *way);                         /* SET: what has the focus */
uint32_t video_panel_tap(struct video_panel_way *way, uint32_t at);              /* a finger: "at" from video_panel_at() */
uint32_t video_panel_back(struct video_panel_way *way);                          /* a list or a page back; on the first page nothing */
void video_panel_move(struct video_panel_way *way, uint32_t down);               /* the focus: over the lines and the head, and round */
void video_panel_fit(struct video_panel_way *way);                               /* the lines can have become fewer: focus and first line are there again */

/* ---- the panel as a row of the quick row (video_panel.c). "display": 0 rear screen, 1 viewfinder ---- */
struct video_panel_state {
    struct video_panel_way way;     /* worker */
    uint32_t right, ticks;          /* worker: its side; ticks since the note came */
    volatile uint32_t word;         /* worker: what is wanted now, video_panel_word() */
    struct video_panel_words words; /* Canon's GUI task */
};
extern struct video_panel_state video_panel_state;
void video_panel_open(uint32_t display);              /* worker, before the row opens */
void video_panel_step(uint32_t display);              /* worker, every tick while it is open, after all choices */
uint32_t video_panel_key(uint32_t key);               /* worker: QUICK_KEY_LEFT goes up, QUICK_KEY_RIGHT down, or QUICK_KEY_SET. enum video_panel_does */
uint32_t video_panel_finger(uint32_t x, uint32_t y);  /* worker: a tap there, in 720 x 480 steps. enum video_panel_does */
uint32_t video_panel_box(uint32_t word);              /* where a finger is its, as a QUICK_BOX */
uint32_t video_panel_draw(const uint32_t view[LIVE_VIEW_WORDS], struct live_dialog_item *out); /* Canon's GUI task. view: display, word, number of the line */
#endif
