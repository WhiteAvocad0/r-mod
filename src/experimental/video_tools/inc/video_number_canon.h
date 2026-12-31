/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_NUMBER_CANON_H
#define R5_VIDEO_NUMBER_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the page with a number, more than those of video_page_canon.h. The camera's table is in video_number_page.c; a test puts in its own. */
struct video_number_pair { uint32_t item, how; };
struct video_number_api { /* more of Canon's functions than struct video_page_api has */
    uint32_t (*finger)(uint32_t function, uint32_t focus, uint32_t item, uint32_t action, uint32_t *state); /* calls the function for a digit or button */
    uint32_t (*arrow)(uint32_t function, uint32_t action, uint32_t *state);                                /* and for an arrow */
    void (*frames)(uint32_t page, uint32_t (*frames)[4], uint32_t count);
    void (*focus)(uint32_t page, uint32_t item);
    uint32_t (*touch_is_on)(void);
    void (*only_touch)(uint32_t dialog, const struct video_number_pair *items, uint32_t count); /* 1: the item is seen only while touch is on in the camera */
    void (*look)(uint32_t dialog, uint32_t item, uint32_t free);                               /* a patch behind an arrow: 0 pressed */
    void (*move)(uint32_t dialog, uint32_t x, uint32_t y, uint32_t item);
};
extern const struct video_number_api video_number_api;
#endif
