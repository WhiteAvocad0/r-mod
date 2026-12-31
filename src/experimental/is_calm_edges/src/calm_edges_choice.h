/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_CHOICE_H
#define R5_CALM_EDGES_CHOICE_H
#include "calm_edges_camera.h"
#include "../inc/calm_edges_choice_canon.h"
/* Calm Edges as the fourth choice of Canon's [Digital IS], beside Off, On and Enhanced, which stay Canon's.
 *
 *   calm_edges_choice.c  the choice itself, and what is asked before anything of ours is shown
 *   calm_edges_list.c    the fourth line of the list in the menu, and the row of the menu page
 *   calm_edges_quick.c   the fourth button of the quick control (Q)
 *   calm_edges_overview.c  the overview page with all settings, and the page with the buttons behind its entry Digital IS
 *   calm_edges_dials.c   the dial functions, the screen behind the M-Fn button
 *   calm_edges_symbol.c  its symbol, which the camera makes out of its own symbol of Enhanced
 *   calm_edges_keep.c    a file on the card, so that the choice is still there after power off
 *
 * Canon tells its lines and buttons apart by a number only. Ours has one that no list of Canon's has, CE_OWN. It never gets into a setting: what
 * Canon stores is 0 Off, 1 On or 2 Enhanced, always. That Enhanced means Calm Edges is a word of ours beside it. So a camera that starts without
 * R Mod, or without our file, simply has Canon's Enhanced.
 *
 * Everything here is asked anew at each call. One no, and the user has Canon's own list or buttons. */

#define CE_OWN 0x102u             /* Calm Edges. The largest number in any of Canon's lists is 0xFF */
#define CE_PLAIN 0x101u           /* only in the quick control: Canon's Enhanced while Calm Edges is on */
#define CE_CANONS_ENHANCED 2u     /* in Canon's setting */
#define CE_TEXT 0x1B94u           /* number of our text: one that Canon has deleted, and that nothing in its program names */
#define CE_IMAGE_OFF 0x4A9u       /* numbers of Canon's symbols of Off, On, */
#define CE_IMAGE_ON 0x4A1u
#define CE_IMAGE_ENHANCED 0x4A5u  /* and Enhanced */
#define CE_IMAGE_OTHER 0x154u     /* the other one of the two: ours, and while Calm Edges is on Canon's. A picture that Canon has deleted */
#define CE_IMAGE_PLAIN 0x4F6u     /* always Canon's Enhanced, and always ours, for the dial functions: a step there does not ask for the pictures again. */
#define CE_IMAGE_OWN 0x4F7u       /* Two more that Canon has deleted */
#define CE_IMAGE_WORDS 1046u      /* room for our symbol with its length */
#define CE_TABLE_WORDS 2729u      /* our copy of Canon's table of pictures */
#define CE_CTRL_STACK 0x800u      /* own choice: so many bytes of Canon's stack have to be free when it calls us. We need less than 300 */

enum ce_place { CE_AT_LIST, CE_AT_GET, CE_AT_SET, CE_AT_ROW, CE_AT_BUTTONS, CE_AT_PICK, CE_AT_CHOICES, CE_AT_VALUE };
/* Why something of ours is not there. The value beside it is what was found */
enum ce_no_why {
    CE_FINE,
    CE_NO_START,   /* R Mod is not active */
    CE_NO_LINES,   /* not Canon's three lines: count in its copy << 16 | count for the window. Two each is photo mode */
    CE_NO_TASK,    /* another task than CtrlSrv */
    CE_NO_STACK,   /* bytes that are free; 0: we are not on the stack of this task */
    CE_NO_MODE,    /* not the menu, or not the screen for these choices */
    CE_NO_TEXT,    /* what stands in the place of our text; 0: Canon's table of texts is not as we know it */
    CE_NO_VALUE,   /* a number that is neither Canon's nor ours */
    CE_NO_COPY,    /* the window has its lines somewhere else */
    CE_NO_PAGE,    /* the menu page is not there */
    CE_NO_ROOM,    /* only for the rows: Canon's help has a third line in this language */
    CE_NO_RECORD,  /* Canon cannot get to our copy of the record */
    CE_NO_PICTURE, /* Canon does not look for pictures in our table */
    CE_NO_BUTTONS, /* not Canon's three buttons */
    CE_NO_WORDS    /* the lines are not Canon's Off, On, Enhanced, word for word: their checksum */
};
struct ce_no { uint32_t why, value; };
#define CE_YES ((struct ce_no){CE_FINE, 0u})

/* ---- calm_edges_choice.c ---- */
uint32_t ce_choice_read(void);            /* 1: Calm Edges is chosen, also while Canon's setting is another one for a while: then it rests */
void ce_choice_set(uint32_t wanted);      /* by the user; CtrlSrv only */
uint32_t ce_choice_changes(void);         /* how often the user has chosen since the start */
void ce_choice_give(uint32_t kept);       /* the worker has read it from the card. A choice of the user counts more */
uint32_t ce_choice_now(void);             /* 1: Digital IS works as Calm Edges: Canon's setting is Enhanced, and Calm Edges is chosen */
struct ce_no ce_caller_ask(void); /* R Mod active, task CtrlSrv, enough of its stack free */
uint32_t ce_rom_ok(uint32_t address);     /* 1: in Canon's first ROM, with room for a name behind it */
uint32_t ce_ram_ok(uint32_t address, uint32_t bytes);
uint32_t ce_letters_ok(uint32_t address); /* 1: a text or a name can be read there */
uint32_t ce_letters_read(uint32_t address); /* four of them, from any address */
uint32_t ce_texts_find(void);             /* Canon's table of texts, a word for each number; 0: there is no such table */
struct ce_no ce_text_ask(void);           /* our text is in it, or could be */
struct ce_no ce_text_put(void);           /* it is in it now */
uint32_t ce_sum(uint32_t address, uint32_t words); /* a checksum (FNV-1a, word by word) */
void ce_refuse(enum ce_place place, struct ce_no no); /* for ce_refused */
struct ce_refused { volatile uint32_t count, place, why, value; };
extern struct ce_refused ce_refused;      /* the last no: for a debugger and the tests */

/* ---- when our choice has changed ---- */
void ce_shown_forget(void);               /* Canon draws again whatever shows the choice; CtrlSrv only */
void ce_signs_forget(void);               /* only its signs on the live picture */
struct ce_no ce_name_put(uint32_t ours);  /* text 0x1578 is Calm Edges, or Canon's Enhanced; CtrlSrv only */
void ce_overview_strip(uint32_t asks);    /* 1: now it is Quick Control that asks for the values, 0: no more */
/* ---- calm_edges_dials.c: is it the screen behind the M-Fn button that asks for the values? ---- */
enum ce_dials { CE_DIALS_NONE, CE_DIALS_CANONS, CE_DIALS_OURS }; /* no; yes, with Canon's three; yes, with our four */
uint32_t ce_dials_ask(uint32_t list);     /* list: where Canon wants to know the place of the values; 0: it asks for something else */

/* ---- the other files, by the worker ---- */
void ce_symbol_step(void);
struct ce_no ce_symbol_ask(void);         /* CtrlSrv: Canon looks for pictures in our table */
void ce_keep_step(void);
#endif
