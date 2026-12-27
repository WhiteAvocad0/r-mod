/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_VIDEO_MENU_CANON_H
#define R5_VIDEO_MENU_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the two entries of Canon's Setup menu, without the pages. The camera's table is in video_menu.c; a test puts in its own. */
struct video_menu_api {
    uint32_t (*read)(uint32_t address);
    uint32_t (*dialog)(uint32_t page);        /* the dialog that shows this page of the menu, or 0 */
    const uint32_t *(*row)(uint32_t n);       /* a row of the page: number of the entry, number of its item in the dialog */
    void (*name)(uint32_t dialog, uint32_t item, uint32_t entry); /* gives a row its name again */
    void (*draw)(uint32_t dialog);
};
extern const struct video_menu_api video_menu_api;
#endif
