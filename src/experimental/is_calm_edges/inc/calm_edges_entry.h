/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_ENTRY_H
#define R5_CALM_EDGES_ENTRY_H
#include <stdint.h>
/* The way into Calm Edges: the only header of this folder that other code of R Mod includes. These functions are in an image only with
 * --calm-edges, which sets R5_CALM_EDGES. */
void calm_edges_step(void);        /* every 20 ms, on R Mod's worker (xpan/resident/sound_worker.c) */
void calm_edges_angle_entry(void); /* the two hooks on Canon's task EIS, for the table of the hooks (xpan/feature_pages.c) */
void calm_edges_words_entry(void);
/* The hooks of the choice in Canon's menu, Quick Control and overview page, task CtrlSrv. Canon jumps here instead of into its own function, with the
 * registers and the return address of its caller */
uint32_t ce_list_lines_entry(uint32_t *lines, uint32_t *count); /* a list opens and copies its lines */
void ce_list_row_entry(uint32_t value); /* the row [Digital IS] of the menu page is written */
uint32_t ce_quick_buttons_entry(uint32_t entry); /* the buttons of an entry of the quick control */
uint32_t ce_quick_symbol_entry(uint32_t entry, uint32_t value, uint32_t symbol); /* the symbol on a button */
uint32_t ce_quick_pick_entry(uint32_t entry, uint32_t value); /* a button was chosen */
uint32_t ce_choices_entry(uint32_t list); /* which values Digital IS has: writes where they stand to "list", gives their count */
uint32_t ce_name_entry(uint32_t value); /* the number of the text for a value */
uint32_t ce_submenu_mark_entry(uint32_t index); /* the page behind the entry marks a button */
uint32_t ce_submenu_tap_entry(uint32_t item, uint32_t event); /* and a finger is on one */
uint32_t ce_dials_picture_entry(uint32_t value, uint32_t answer); /* the picture of a value on the screen behind the M-Fn button */
/* In the middle of two functions of Canon that know all settings, at the place for Digital IS (calm_edges_hooks.S) */
void ce_value_entry(void);
void ce_value_set_entry(void);
#endif
