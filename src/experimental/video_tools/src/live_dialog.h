/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_LIVE_DIALOG_H
#define R5_LIVE_DIALOG_H
#include <stdint.h>
#include "live_dialog_canon.h"
/* Declarations, no hardware.
 * A dialog of R Mod over the live picture: coloured fields with words, drawn by Canon's own window system, in standby and while
 * recording. It takes no button and no finger. Canon shows its histogram in the same way.
 *
 * A part of R Mod that wants one (its "owner") says at every tick what should be on the screen: a view, a few words that hold
 * everything the picture depends on. Another view is a new dialog. The rest is done here:
 *
 *   live_dialog.c        when a dialog is made and removed
 *   live_table.c         the table in which Canon finds it
 *   live_dialog_items.c  fields and words in the form in which Canon keeps its dialogs
 *
 * Two tasks. The worker (sound_worker.c, every 20 ms) compares the view that is wanted with the one that is drawn. When they differ, it
 * asks for one of Canon's timers, which calls live_dialog_apply() on Canon's own task for its GUI. All calls of the window system are
 * there, because Canon makes them on that task only. Each word below has one writer.
 *
 * Changed in Canon's memory: the word CANON_DIALOG_TABLE. It leads to Canon's table of dialogs in the ROM, and then to a copy that has
 * R Mod's dialogs behind Canon's own. Canon reads it only when it makes a dialog. Nothing is stored; at power off all of it is gone. */

/* ---- what stands in a dialog (live_dialog_items.c) ----
 * Places count from the upper left in 720 x 480 steps on the rear screen, 720 x 540 in the viewfinder. */
enum {
    LIVE_ITEM_FIELD, /* a filled rectangle with a white edge */
    LIVE_ITEM_WORD,  /* white letters with a black edge, in the middle */
#ifdef R5_QUICK_ROW
    LIVE_ITEM_BUTTON,  /* the ground of Canon's own touch icons over the live picture, with round corners; "colour": enum live_button */
    LIVE_ITEM_PICTURE, /* a picture of Canon's, white with a black edge; "colour": its number */
    LIVE_ITEM_GROUND,  /* a black rectangle through which nothing is seen */
    LIVE_ITEM_TEXT,    /* one line at "text", up to LIVE_TEXT_LETTERS letters */
#endif
};
/* Canon's look of such a button: as usual, half transparent; chosen; and as usual on a LIVE_ITEM_GROUND */
enum live_button { LIVE_BUTTON_USUAL, LIVE_BUTTON_CHOSEN, LIVE_BUTTON_SOLID };
#ifdef R5_QUICK_ROW
#define LIVE_TEXT_LETTERS 47u
enum { LIVE_TEXT_LEFT, LIVE_TEXT_MIDDLE, LIVE_TEXT_RIGHT, LIVE_TEXT_GREY = 4 /* added */ };
#endif
struct live_dialog_item {
    uint16_t kind;
    int16_t x, y;
    uint16_t w, h;
    uint16_t colour; /* of a field: its number in Canon's table of 512 colours; for the other kinds see above */
    uint16_t points; /* size of the letters */
#ifdef R5_QUICK_ROW
    union {
        char word[8];
        const char *text; /* stays until live_dialog_write() has written it */
    };
#else
    char word[8];    /* up to 7 letters */
#endif
};
#define LIVE_DIALOG_HEAD_BYTES 76u
#define LIVE_FIELD_BYTES 72u
#define LIVE_WORD_BYTES 92u
#define LIVE_BUTTON_BYTES 80u
#define LIVE_PICTURE_BYTES 88u
#define LIVE_DIALOG_MODEL 66u /* Canon's histogram dialog, a window over the whole screen */
/* 1: its head and window are as we know them. "canon" is Canon's table of dialogs */
uint32_t live_dialog_model_ok(uint32_t canon);
/* Writes the dialog for Canon. "canon" is Canon's table of dialogs, from whose histogram dialog the head is copied, so that this file holds
 * none of it. Returns the bytes, or 0: that dialog has another form, or there is no room. Then "out" is no dialog. */
uint32_t live_dialog_write(uint32_t canon, const struct live_dialog_item *item, uint32_t count, uint32_t *out, uint32_t room);

/* ---- when it is there (live_dialog.c) ---- */
#ifdef R5_FALSE_COLOR
#define LIVE_COLOUR_PAGES 1
#else
#define LIVE_COLOUR_PAGES 0
#endif
#if defined(R5_MARKERS) && R5_MARKERS
#define LIVE_MARKER_PAGES 8
#else
#define LIVE_MARKER_PAGES 0
#endif
#ifdef R5_QUICK_ROW
#define LIVE_TOUCH_PAGES 1
#else
#define LIVE_TOUCH_PAGES 0
#endif
#define LIVE_VIDEO_PAGES (6 + LIVE_TOUCH_PAGES + LIVE_COLOUR_PAGES + LIVE_MARKER_PAGES) /* VIDEO_PAGES: a page is there only with its tool */
enum { LIVE_KEY_OF_FALSE_COLOR, LIVE_VIDEO_PAGE /* the first page of the menu, made by video_page.c */, LIVE_QUICK_ROW = LIVE_VIDEO_PAGE + LIVE_VIDEO_PAGES };
#ifdef R5_QUICK_ROW
#define LIVE_DIALOGS (LIVE_QUICK_ROW + 1u) /* the key, the pages, and the quick row */
#elif defined(R5_VIDEO_MENU)
#define LIVE_DIALOGS (0u + LIVE_QUICK_ROW) /* how many places the table has: the key, and the pages */
#else
#define LIVE_DIALOGS 1u
#endif
#define LIVE_VIEW_WORDS 4u

enum live_dialog_why { /* why there is no dialog; the next try comes by itself */
    LIVE_FINE,
    LIVE_NOT_WANTED, /* the view changed or went before the dialog was made */
    LIVE_NO_FORM,    /* the owner or live_dialog_write() could not write it */
    LIVE_NO_TABLE,   /* Canon's table of dialogs is another one */
    LIVE_REFUSED,    /* Canon made no dialog */
    LIVE_NO_TIMER,   /* Canon gave no timer */
    LIVE_FEW_TIMERS, /* too few of Canon's timers are free */
    LIVE_LOST,       /* Canon took the timer and did not call for five seconds */
    LIVE_GONE,       /* Canon has deleted the dialog without telling */
    LIVE_UNKNOWN     /* a new dialog does not have its number and its function where we look for them, so it was removed at once */
};
#define LIVE_DIALOG_NUMBER 0x08u /* the place in a dialog of Canon's, in bytes: its number in the table of dialogs */

struct live_dialog_owner { /* constant */
    uint32_t number;       /* LIVE_KEY_OF_FALSE_COLOR ... */
    uint32_t *resource;    /* where the dialog is written */
    uint32_t (*wanted)(uint32_t view[LIVE_VIEW_WORDS]); /* 1 and the view, view[0] is the display; or 0. On both tasks */
    uint32_t (*write)(const uint32_t view[LIVE_VIEW_WORDS]); /* Canon's task: writes the dialog, 0: not possible now. No dialog made from it is open */
    /* Canon's calls do not say which dialog they mean, so each owner has three functions of its own that pass them on */
    live_dialog_call apply, cancelled;
    live_dialog_handler event;
};
struct live_dialog {
    /* worker */
    uint32_t asked[LIVE_VIEW_WORDS]; /* the view of the last request; it stays while the request is open */
    uint32_t asked_on;               /* 1: a dialog was asked for, 0: none */
    volatile uint32_t posted;        /* number of the last request */
    uint32_t seen, waited;           /* the last request whose answer was seen, ticks since the open one */
    uint32_t pause;                  /* ticks until the next request */
    uint32_t refused;                /* enum live_dialog_why of the worker */
    uint32_t logged;                 /* what the last row in the log said */
    /* Canon's task */
    volatile uint32_t begun, served; /* requests: at work, answered */
    volatile uint32_t dialog;        /* Canon's dialog, 0: none */
    volatile uint32_t why, made;     /* enum live_dialog_why of the last request; dialogs since the start */
    uint32_t drawn[LIVE_VIEW_WORDS]; /* what the dialog shows */
};

/* ---- the table in which Canon finds the dialogs (live_table.c) ---- */
uint32_t live_table_ready(void);  /* worker: puts it in if needed. 1: Canon finds our dialogs */
uint32_t live_table_in_use(void); /* both tasks, writes nothing: 1, Canon uses it now */
uint32_t live_table_number(uint32_t owner); /* Canon's number for the dialog of this owner */
/* Canon's task, after the dialog is written and before it is made: the table leads to it from now on */
void live_table_put(uint32_t owner, const uint32_t *resource);

/* 1: the live picture is on this display (0 rear screen, 1 viewfinder), without a menu, playback, Quick Control or a message */
uint32_t live_dialog_picture(uint32_t display);
/* Worker, at every tick of the owner */
void live_dialog_step(struct live_dialog *d, const struct live_dialog_owner *owner);
/* Canon's task, from the owner's three functions */
void live_dialog_apply(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t request);
void live_dialog_cancelled(struct live_dialog *d, uint32_t request);
uint32_t live_dialog_event(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t dialog, uint32_t event, uint32_t argument);

/* ---- the dials ----
 * Canon sends them as events of a dialog or of a page of its menu: two numbers for each dial, one for each direction, at each step. A step has no
 * release. Forward is a step to the right, or up with a number. For the quick control dials the even number is forward, for the main dial the odd one. */
#define LIVE_DIAL_FIRST 0x81Cu /* and 0x81D: quick control dial 1, on the rear. None of the three dials sends 0x81E and 0x81F, which count the same way */
#define LIVE_DIAL_TOP 0x820u   /* and 0x821: quick control dial 2, on the top at the rear */
#define LIVE_DIAL_MAIN 0x824u  /* and 0x825: the main dial, on the top at the front */
enum live_dial { LIVE_DIAL_NONE, LIVE_DIAL_FORWARD, LIVE_DIAL_BACK };
/* Which way a dial was turned. NONE: the event is of no dial */
static inline __attribute__((always_inline)) uint32_t live_dial(uint32_t event)
{
    const uint32_t odd = event & 1u, pair = event - odd, main = pair == LIVE_DIAL_MAIN;
    if (!main && pair - LIVE_DIAL_FIRST > LIVE_DIAL_TOP - LIVE_DIAL_FIRST)
        return LIVE_DIAL_NONE;
    return odd == main ? LIVE_DIAL_FORWARD : LIVE_DIAL_BACK;
}

#ifdef R5_VIDEO_MENU
/* The parts of a request to Canon's GUI task, for one that makes no dialog */
uint32_t live_request_free(struct live_dialog *d);   /* worker, at every tick: 1, no request is open and a new one may be made */
uint32_t live_request_timers(struct live_dialog *d); /* worker: 1, enough of Canon's timers are free */
void live_request_post(struct live_dialog *d, const struct live_dialog_owner *owner); /* worker: only owner->apply and ->cancelled are used */
void live_request_log(struct live_dialog *d, uint32_t number);        /* worker: one row in Canon's log when something has changed */
uint32_t live_request_claim(struct live_dialog *d, uint32_t request); /* Canon's task, first: 0, it was given up, touch nothing */
void live_request_answer(struct live_dialog *d, uint32_t why, uint32_t request); /* Canon's task, last */
#endif
#endif
