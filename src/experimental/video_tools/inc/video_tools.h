/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_TOOLS_H
#define R5_VIDEO_TOOLS_H
#include <stdint.h>
/* Declarations, no hardware.
 * The way into the video tools: the only header of theirs that other code of R Mod includes. A function is in an image only with the option of its
 * tool, whose define stands beside it. What the video tools need from Canon stands in the other headers of this folder, NAME_canon.h. */

/* ---- the worker calls them at every tick, every 20 ms, in this order (xpan/resident/sound_worker.c) ---- */
void video_choice_step(void);    /* R5_SCOPES: the choice and its file on the card */
void markers_step(void);         /* R5_MARKERS: looks where the live picture is, and plans the framing lines anew when it has moved */
void false_color_step(void);     /* R5_FALSE_COLOR: gives the display's level unit the colors, and takes them out again */
void false_color_key_step(void); /* R5_FALSE_COLOR_KEY: the key to these colors */
void scopes_step(void);          /* R5_SCOPES: gives the waveform unit its next map, and shows the finished one */
void counted_step(void);         /* R5_COUNTED: a part of the next map of a diagram that the processor makes */
void video_page_step(void);      /* R5_VIDEO_MENU: makes the pages known to Canon, and notices when one went away */
void canon_histogram_step(void); /* R5_VIDEO_MENU: Canon's own histogram is away while a diagram is there */
void scopes_marks_step(void);    /* R5_VIDEO_MENU: marks in the live picture what the diagram counts apart */
void quick_row_step(void);       /* R5_QUICK_ROW: the row of buttons over the live picture */

/* ---- hooks, which xpan/feature_pages.c puts into Canon's code; only a jump leads there ---- */
void markers_draw_entry(void);     /* markers_hook.S, R5_MARKERS: Canon's task that draws the AF frames */
void scopes_lists_load_entry(void); /* memory_right_hook.S, R5_SCOPES: Canon loads its lists of memory users */
void scopes_open_entry(void);      /* waveform_open_hook.S, R5_SCOPES: Canon prepares the live view */
void video_menu_text_entry(void);  /* video_menu_hook.S, R5_SCOPES: Canon asks for a text of its menu */
void video_menu_start_entry(void); /* video_menu_hook.S, R5_SCOPES: Canon asks what an entry of its menu starts */
void quick_touch_entry(void);      /* quick_touch_hook.S, R5_QUICK_ROW: Canon's GUI gets an event */

/* ---- the right of the waveform unit to write into memory (memory_right_driver.c), R5_SCOPES ---- */
#define SCOPES_LISTS_WORDS 211u
extern uint32_t scopes_lists[SCOPES_LISTS_WORDS]; /* Canon finds its lists here (hook of one word) */
/* Fills scopes_lists from Canon's own and adds the unit: once, at the start, before Canon's code can see them. Afterwards nobody
 * writes them. 0: these are not the known lists; then R Mod changes no page of Canon's and does not start. */
uint32_t scopes_lists_prepare(void);
extern uint32_t scopes_canons_list; /* where Canon's own list for memory window 2 lies: Canon gets it while no diagram is chosen */

/* ---- the question of the hooks for events, R5_QUICK_ROW: quick_touch_hook.S, and xpan/combo_observe_hook.S in an image with --screenshot ---- */
uint32_t quick_touch_take(const volatile uint32_t *slot); /* hook: 1, the event is ours and Canon must not get it */
#endif
