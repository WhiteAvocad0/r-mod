/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GUIDE_CAMERA_H
#define GUIDE_CAMERA_H
#include "live_dialog.h"
#include "markers.h"
/* What camera.py calls and reads (host_camera.c, host_key.c) */
#define GUIDE_ITEMS 64u
#define GUIDE_PLAN_WORDS 44u
extern struct live_dialog_item guide_items[GUIDE_ITEMS];
extern uint32_t guide_count;
void guide_reset(void);
const char *guide_title(void);
uint32_t guide_pages(void);
uint32_t guide_has_tabs(uint32_t page);
uint32_t guide_tab_space(void);
uint32_t guide_plan_words(void);
uint32_t guide_plan(uint32_t display, uint32_t out[GUIDE_PLAN_WORDS]);
uint32_t guide_counted(uint32_t display, uint32_t rgb, uint32_t playback, const uint8_t *points, const uint32_t picture[5], uint32_t out[GUIDE_PLAN_WORDS], uint32_t *map);
void guide_zebra(const uint32_t percent[2]);
void guide_finish(uint32_t *map, uint32_t signal);
uint32_t guide_markers(uint32_t display, const struct markers_picture *picture, struct markers_box *boxes);
void guide_panel(uint32_t display, uint32_t page, uint32_t list, uint32_t first, uint32_t focus, uint32_t right);
void guide_hint(void);
void guide_row(uint32_t display, uint32_t row, uint32_t free, uint32_t focus, uint32_t measure);
uint32_t guide_key(void);
uint32_t guide_colour(uint32_t place);
#endif
