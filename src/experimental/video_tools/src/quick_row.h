/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_QUICK_ROW_H
#define R5_QUICK_ROW_H
#include <stdint.h>
#include "live_dialog.h"
#include "quick_row_canon.h"
#include "video_settings.h"
#include "video_tools.h"
/* Declarations, no hardware.
 * Opt-in --quick-row (needs --video-menu): the most used settings of the diagrams as a row of buttons over the live picture, in standby and while
 * recording, without the menu. Movie mode only.
 *
 *   rear screen   a button with a small histogram in the lowest line. A tap on it opens the row, a tap on a button chooses, an X in its place closes
 *                 The row has a second line above the first when it is full
 *   viewfinder    the depth-of-field button, or SET or Magnify if so chosen in the menu, held for one second, opens and closes the row;
 *                 the dials or the joystick go from button to button, SET chooses. The row closes by itself after
 *                 8 seconds without an input. The button opens the row on the rear screen too
 *
 * The first row: Off, Wave, Vector, Marks (in an image with the framing lines), Place, the side, the size, Menu. Wave and Vector, pressed again, open a
 * row of their own, with the types and the gain. There Select Line, pressed again, opens one more: Up and Down move the line by 10 or by 1, and go on by
 * themselves while they are held; Line shows its number and puts it in the middle. Place says Locked, and after a press Free: then a finger on the diagram moves it, on the rear screen, in standby and while recording,
 * and a tap on it does nothing. The buttons look like Canon's own touch icons over the live picture. It is locked again when the row closes.
 * The diagrams of the processor (counted.h), in an image that has them, stand beside Wave and Vector, and in the viewfinder in the row of Vector.
 * The CIE diagram is one measurement, so its button says Measuring, and then Measure again for as long as the diagram stands.
 * Fullscreen has one place, so there is no side and no lock. Each button changes a setting of the menu (video_settings.h), so menu and row always
 * agree and the choice stays after power off.
 *
 *   quick_row.c        when the row is there, and what a button does; worker, and Canon's GUI task for the dialog
 *   quick_row_items.c  which buttons, where, and their words
 *   quick_line.c       the buttons that move the line of Select Line
 *   quick_touch.c      which finger is ours: hook in Canon's function for events of the GUI, quick_touch_hook.S
 *   quick_keys.c       the depth-of-field button, and dials, joystick and SET for the viewfinder
 *   quick_hold.c       another key in place of the depth-of-field button
 *   quick_hint.c       the hint in the viewfinder which button opens the row
 *   quick_drag.c       the diagram follows a finger
 *   quick_tap.c        a tap on the diagram changes its size, when the menu says so
 *   quick_menu.c       the button Menu: Canon's menu, and R Mod's page in it
 *   video_panel.c      the same button while recording: the pages as a panel in place of the row (video_panel.h)
 *
 * Changed in Canon: nothing but the hook. A finger that goes down on a field of ours never reaches Canon, every other one does. The same for the key that
 * was chosen in place of the depth-of-field button, while it is held; a short press of it reaches Canon when it is let go. */

/* ---- the buttons (quick_row_items.c) ---- */
enum { QUICK_CLOSED, QUICK_FIRST, QUICK_WAVEFORM, QUICK_VECTOR, QUICK_LINE_NUMBER, /* the rows. The last one belongs to Select Line */
       QUICK_PANEL = 7 }; /* and in their place the panel with the pages of the menu (video_panel.h) */
enum quick_button {
    QUICK_NONE, /* this place is empty now */
    QUICK_OFF, QUICK_WAVE, QUICK_VECT, QUICK_MARKS, QUICK_LOCK, QUICK_SIDE, QUICK_SIZE,
    QUICK_BACK, QUICK_LINE, QUICK_LINE_SPOT, QUICK_ONE_LINE, QUICK_RGB, QUICK_YPBPR, /* the types in the order of VIDEO_SET_WAVEFORM_TYPE */
    QUICK_NORMAL, QUICK_SPOT, /* and of VIDEO_SET_VECTOR_TYPE */
    QUICK_LINES,
    QUICK_GAIN, /* of the diagram that is chosen, as QUICK_SIZE */
    QUICK_MENU,
#ifdef R5_HISTOGRAM
    QUICK_HISTOGRAM,
#endif
#ifdef R5_CIE
    QUICK_CIE,
#endif
    QUICK_UP_10, QUICK_UP_1, QUICK_MIDDLE, QUICK_DOWN_1, QUICK_DOWN_10, /* of QUICK_LINE_NUMBER. Middle shows the number of the line */
};
/* All that the picture of the row depends on, in one word: the second one of its view (live_dialog.h). The first one is the display, and the third one the number
 * of the line while the row for it is open. */
#define LOOK_ROW 7u           /* the row, bits 0 to 2 */
#define LOOK_ON 0x8u          /* the diagram is on, on this display */
#define LOOK_VECTOR 0x10u     /* the vectorscope is chosen */
#define LOOK_LEFT 0x20u       /* it stands at the left */
#define LOOK_SIZE_AT 6u       /* 2 bits: size of the diagram that is chosen */
#define LOOK_TYPE_AT 8u       /* 3 bits: VIDEO_SET_WAVEFORM_TYPE */
#define LOOK_MARKS 0x800u     /* framing lines */
#define LOOK_CLIP 0x1000u     /* recording: Canon opens no menu, so Menu opens the panel */
#define LOOK_FOCUS_AT 13u     /* 4 bits: 1 + the place that SET presses, 0: rear screen */
#define LOOK_FREE 0x20000u    /* a finger moves the diagram */
#define LOOK_FULL 0x40000u    /* the diagram has the size Fullscreen, and so one place */
#define LOOK_SOLID 0x80000u   /* the diagram can lie under the row: the buttons have a ground through which it is not seen */
#define LOOK_LINES 0x100000u  /* circle, cross, boxes and skin line of the vectorscope */
#define LOOK_SPOT 0x200000u   /* its spot */
#define LOOK_GAIN_AT 22u      /* 2 bits: gain of the diagram that is chosen */
#ifdef VIDEO_COUNTED_KINDS
#define LOOK_HISTOGRAM 0x40000000u /* the histogram is chosen, which has the window of the waveform (counted.h), */
#define LOOK_CIE 0x20000000u       /* or the CIE diagram, with LOOK_VECTOR: it has the window of the vectorscope */
#define LOOK_MEASURING 0x1000000u  /* it is being measured, */
#define LOOK_MEASURED 0x2000000u   /* or it stands, and a press on its button measures again. Neither: there is no diagram now, as with HLG */
#define LOOK_WORDS (LOOK_MEASURING | LOOK_MEASURED) /* other words on a button, that means the same: a press counts, whichever of them it has read */
#else
#define LOOK_WORDS 0u
#define LOOK_HISTOGRAM 0u
#define LOOK_CIE 0u
#endif
#define LOOK_COUNTED (LOOK_HISTOGRAM | LOOK_CIE)
/* 1: the button of the waveform or of the vectorscope stands for what is chosen. On the rear screen the other diagrams have buttons beside these two; the
 * one line of the viewfinder has no room for them, so there they stand in the row of the vectorscope. LOOK_VECTOR_ROW tells which of the two buttons. */
#define LOOK_OF_BUTTON(look) (!((look) & LOOK_COUNTED) || ((look) & 15u << LOOK_FOCUS_AT))
#define LOOK_VECTOR_ROW (LOOK_VECTOR | LOOK_COUNTED)
#ifdef R5_HISTOGRAM
#define QUICK_WITH_HISTOGRAM 1u
#else
#define QUICK_WITH_HISTOGRAM 0u
#endif
#ifdef R5_CIE
#define QUICK_WITH_CIE 1u
#else
#define QUICK_WITH_CIE 0u
#endif
#define QUICK_PLACES (8u + QUICK_WITH_HISTOGRAM + QUICK_WITH_CIE) /* the most of a row */
#define QUICK_HISTOGRAM_PLACE 4u /* in the vectorscope's row of the viewfinder */
#define QUICK_CIE_PLACE (QUICK_HISTOGRAM_PLACE + QUICK_WITH_HISTOGRAM)
#define QUICK_LINE_PLACES 7u  /* and of one line of it; the others stand above, at the right */
/* Places in 720 x 480 steps, those for the finger multiples of 4 (quick_touch.c). The symbol stands between Canon's touch fields for exposure compensation, up to 486, and
 * ISO, from 563 on; the row between those of the AF method, up to 103, and the magnifier, from 632 on, and above the exposure. */
#define QUICK_SYMBOL_LEFT 488u
#define QUICK_SYMBOL_TOP 420u
#define QUICK_SYMBOL_HEIGHT 56u
#define QUICK_WIDTH 72u       /* of a button with the gap behind it, and of the symbol */
#define QUICK_HEIGHT 52u
#define QUICK_RIGHT 608u      /* end of the row on the rear screen */
#define QUICK_TOP 368u
#define QUICK_UPPER_TOP 316u  /* of the second line */
uint32_t quick_row_places(uint32_t look);                /* how many places the row in "look" has, empty ones too */
uint32_t quick_row_button(uint32_t look, uint32_t place); /* enum quick_button */
uint32_t quick_row_items(uint32_t display, uint32_t look, uint32_t line, struct live_dialog_item *out); /* returns how many, QUICK_ITEMS at most */
/* Three grounds, the symbol and its picture, and for each place a button and two words. The viewfinder has no symbol, but a bar under two buttons at most */
#define QUICK_ITEMS (5u + 3u * QUICK_PLACES)
#define QUICK_RESOURCE_BYTES (LIVE_DIALOG_HEAD_BYTES + 3u * LIVE_FIELD_BYTES + LIVE_BUTTON_BYTES + LIVE_PICTURE_BYTES + \
                              QUICK_PLACES * (LIVE_BUTTON_BYTES + 2u * LIVE_WORD_BYTES))

/* ---- the finger (quick_touch.c) ---- */
enum { QUICK_AT_SYMBOL, QUICK_AT_ROW, QUICK_AT_UPPER, QUICK_AT_PANEL, QUICK_AT_DIAGRAM, QUICK_AREAS }; /* the first one that has the finger gets it */
#define QUICK_BOX(x, y, w, h) ((x) / 4u | (y) / 4u << 8 | (w) / 4u << 16 | (h) / 4u << 24) /* one word, so the hook never sees half of it */
struct quick_touch_state {
    volatile uint32_t box[QUICK_AREAS]; /* worker: where a finger is ours, 0: nowhere */
    volatile uint32_t ticks;            /* worker */
    uint32_t seen;                      /* worker: the last tap it has carried out */
    /* the hook, on the task that hands out Canon's events */
    volatile uint32_t contact;          /* the last contact, ours or Canon's: area + 1 (3 bits), number (10), y (9), x (10) where it began */
    volatile uint32_t point;            /* and where our finger is now: QUICK_FINGER_DOWN, the same number, y, x. Written before "contact" */
    volatile uint32_t tapped;           /* the last contact of ours that was a tap */
    uint32_t phase, ours, finger, began, began_in, no_tap;
    uint32_t down;    /* one bit for each finger that is down, as far as is known */
    uint32_t doubted; /* those of them that have not moved since another one went up: their own release may be lost */
};
extern struct quick_touch_state quick_touch_state;
#define QUICK_CONTACT_AREA(contact) (((contact) >> 29) - 1u)
#define QUICK_CONTACT_NUMBER(contact) ((contact) >> 19 & 1023u)
#define QUICK_CONTACT_X(contact) ((contact) & 1023u)
#define QUICK_CONTACT_Y(contact) ((contact) >> 10 & 511u)
#define QUICK_FINGER_DOWN 0x80000000u
uint32_t quick_touch_tap(void);                           /* worker, once in each tick: the contact that was a tap, or 0 */

/* ---- the diagram follows a finger (quick_drag.c) ---- */
struct quick_drag_state { /* worker */
    uint32_t contact;       /* the last one that was looked at */
    uint32_t held;          /* 1: it began on the diagram while that was free, and the finger is still down */
    uint32_t vector, moved; /* which diagram; 1: the finger has gone so far that it is no tap */
    uint32_t pause;         /* ticks until the next place */
    int32_t x, y;           /* the middle of the diagram when the finger came down */
};
extern struct quick_drag_state quick_drag_state;
uint32_t quick_drag_diagram(void);    /* where the diagram is on the rear screen, as a QUICK_BOX, 0: there is none */
uint32_t quick_drag_box(void);        /* the same, but 0 for one that cannot be moved */
uint32_t quick_drag_moved(uint32_t contact); /* 1: this contact has moved the diagram, or is not the last one: no tap */
void quick_drag_step(uint32_t free);  /* worker, every tick. free: the button Place says Free */

/* ---- a tap on the diagram (quick_tap.c) ---- */
struct quick_tap_state { /* worker */
    uint32_t box;  /* where a tap is ours */
    uint32_t away; /* ticks without a diagram */
};
extern struct quick_tap_state quick_tap_state;
uint32_t quick_tap_box(uint32_t rear); /* worker, every tick, for box[QUICK_AT_DIAGRAM]. rear: 1, the live picture is on the rear screen and nothing over it */
void quick_tap(uint32_t contact);      /* worker: this contact was a tap on it. Normal, 2x and, if so chosen, Fullscreen, one after the other */

/* ---- the line of Select Line (quick_line.c) ---- */
struct quick_line_state { /* worker */
    uint32_t place, by; /* the button that is held down, and by which contact or key */
    uint32_t ticks;     /* since it went down, or until it goes on */
    uint32_t again;     /* the contact or key that has gone on by itself: its release presses nothing more */
};
extern struct quick_line_state quick_line_state;
#define QUICK_BY_KEY 1u                                 /* SET. No contact of a finger is 1 */
uint32_t quick_line_number(void);                       /* as in the menu, from the top, in a movie of the size that is chosen */
void quick_line_press(uint32_t button);
uint32_t quick_line_hold(uint32_t place, uint32_t by);  /* once in each tick. place: 1 + the one that is held down, or 0. 1: it is to go on now */
void quick_line_again(uint32_t button);                 /* then this: one step more */
uint32_t quick_line_was_held(uint32_t by);              /* at the release. 1: it has gone on by itself, so the release is no press */

/* ---- the keys (quick_keys.c) ---- */
enum quick_key { QUICK_KEY_NONE, QUICK_KEY_PART, QUICK_KEY_LEFT, QUICK_KEY_RIGHT, QUICK_KEY_SET }; /* PART: a press that is not over yet */
#define QUICK_LIST 8u
struct quick_key_list { /* one task puts in, the worker takes out */
    volatile uint32_t events[QUICK_LIST];
    volatile uint32_t put, got; /* so far */
};
struct quick_keys_state {
    struct quick_key_list keys, dials; /* SET and joystick, from the hook; dials, from Canon's task for dialogs */
    uint32_t owner[2];                 /* hook: who has the push of the joystick and the press of SET that is not let go yet, enum in quick_keys.c */
    uint32_t emptied;                  /* hook: how often Canon had emptied its list of events when the push of the joystick began */
    uint32_t push, set_down;           /* worker: how far the push is, enum in quick_keys.c; 1: SET is down since the row is open */
    uint32_t waited;                   /* worker: it has seen the release at the head of the list, and acts on it at the next tick */
    uint32_t button_free, button_down; /* worker, depth-of-field button: it was seen released; ticks since the press */
};
extern struct quick_keys_state quick_keys_state;
uint32_t quick_keys_take(const volatile uint32_t *slot); /* hook, for each event of class 0 that is no touch: 1, it is a key of the row */
uint32_t quick_keys_dial(uint32_t event);              /* Canon's task for dialogs, for an event of the row's dialog: 1, a dial, and it is ours */
uint32_t quick_row_wants_keys(void);                   /* both of them ask: the row is open in the viewfinder, and nothing of Canon's is over it */
void quick_keys_begin(void);                           /* worker: the row opens, and nothing of before counts */
uint32_t quick_keys_set_down(void);                    /* worker: 1, SET is held */
uint32_t quick_keys_next(uint32_t upright);            /* worker, in each tick until NONE: enum quick_key. upright: up and down count as left and right */
uint32_t quick_button_long(void);                      /* worker, once in each tick: 1 when the button has been held for a second */

/* ---- another key in place of the depth-of-field button (quick_hold.c) ---- */
#define QUICK_CODE_SET 10u /* pressed; the next number: let go. Canon's numbers of the events of class 0, both even. Canon never repeats these two */
#define QUICK_CODE_MAGNIFY 28u
enum { QUICK_HOLD_SET, QUICK_HOLD_MAGNIFY, QUICK_HOLD_KEYS };
struct quick_hold_state {
    volatile uint32_t code;  /* worker: the press that is ours now, 0: none */
    volatile uint32_t press; /* hook: number of our last press, and a bit while nobody has decided whether it is long or short. Whoever does clears it */
    volatile uint32_t key, began, recording; /* hook: its key, its tick, and CANON_RECORDING_STATE at that time */
    uint32_t owner[QUICK_HOLD_KEYS]; /* hook: who has the press of each key that is not let go yet, enum in quick_hold.c */
};
extern struct quick_hold_state quick_hold_state;
uint32_t quick_hold_take(const volatile uint32_t *slot); /* hook, for each event of class 0 that is no touch: 1, Canon must not get it now */
uint32_t quick_hold_step(uint32_t code); /* worker, once in each tick: 1 when that key has been held for a second. code: 0, no key is ours now */

/* ---- the hint in the viewfinder (quick_hint.c) ---- */
#define QUICK_HINT 0x10000000u /* in the second word of the view: the dialog is the hint, and the lowest bits are the button. No row has this bit */
struct quick_hint_state { /* worker */
    uint32_t ticks, looks; /* since the eye is there and nothing else is; how often it was shown */
    volatile uint32_t on;  /* 1: show it now */
};
extern struct quick_hint_state quick_hint_state;
void quick_hint_step(uint32_t calm); /* every tick. calm: the live picture is in the viewfinder, the row is closed, and no clip is recorded */
uint32_t quick_hint_items(uint32_t button, struct live_dialog_item *out); /* Canon's GUI task; button: value of VIDEO_SET_QUICK_BUTTON. Returns how many */

/* ---- the button Menu (quick_menu.c) ---- */
struct quick_menu_state {
    struct live_dialog request; /* only its request to Canon's GUI task is used, no dialog */
    uint32_t ticks;             /* worker: since the press, 0: nothing to do */
    uint32_t steady, asked;     /* worker: ticks for which Canon's menu stands; the request was made */
    volatile uint32_t wanted;   /* worker: the page may still open */
};
extern struct quick_menu_state quick_menu_state;
void quick_menu_press(void);
void quick_menu_step(void);

/* ---- the row (quick_row.c) ---- */
struct quick_row_state {
    struct live_dialog live;
    volatile uint32_t row;     /* worker: the row that is wanted */
    volatile uint32_t display; /* worker: where it was opened */
    volatile uint32_t focus;   /* worker, viewfinder: the place that SET presses */
    volatile uint32_t closing; /* worker: 1, it closes at the end of this tick and chooses nothing more */
    uint32_t free;             /* worker: 1, a finger moves the diagram */
    uint32_t away, idle;       /* worker: ticks without the live picture, ticks without a key */
    uint32_t made, made_look, old; /* worker: dialogs so far, where the buttons of the newest one are, and the last contact before it */
    uint32_t late, late_ticks; /* worker: a tap that waits for new words on a button, and for how long */
    uint32_t unseen;           /* worker: 1, the row was closed or away and has no new picture yet: no tap waits for it, and a finger that is down means nothing */
    struct live_dialog_item items[QUICK_ITEMS]; /* Canon's GUI task */
    uint32_t resource[QUICK_RESOURCE_BYTES / 4u];
};
extern struct quick_row_state quick_row_state;
void quick_row_put(uint32_t vector, uint32_t place); /* worker: a new place of a diagram, as a button changes a setting */
void quick_row_put_size(uint32_t setting, uint32_t size); /* the same for its size */
void quick_row_put_line(uint32_t part);              /* the same for the line of Select Line, video_line_choose() */
#endif
