/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_TOOLS_H
#define R5_VIDEO_TOOLS_H
#include <stdint.h>
/* Declarations, no hardware.
 * The way into the video tools: the only header of theirs that other code of R Mod includes. A function is in an image only with the option of its
 * tool, whose define stands beside it. What the video tools need from Canon stands in the other headers of this folder, NAME_canon.h. */

/* ---- the worker calls them at every tick, every 20 ms, in this order (xpan/resident/sound_worker.c) ---- */
void markers_step(void);         /* R5_MARKERS: looks where the live picture is, and plans the framing lines anew when it has moved */
void false_color_step(void);     /* R5_FALSE_COLOR: gives the display's level unit the colors, and takes them out again */
void false_color_key_step(void); /* R5_FALSE_COLOR_KEY: the key to these colors */

/* ---- hooks, which xpan/feature_pages.c puts into Canon's code; only a jump leads there ---- */
void markers_draw_entry(void);     /* markers_hook.S, R5_MARKERS: Canon's task that draws the AF frames */

#endif
