/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_PICTURE_LINES_CANON_H
#define R5_PICTURE_LINES_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the lines of a picture. The camera's table is in picture_lines_driver.c; a test puts in its own. */
struct picture_lines_api { /* Canon's functions */
    /* From one place to another, both as low and high word; it waits until all is there. 0: good */
    int32_t (*copy)(uint32_t to_low, uint32_t to_high, uint32_t low, uint32_t high, uint32_t bytes, uint32_t channel, uint32_t mode);
    uint32_t (*channel)(uint32_t use); /* which channel of the copy unit is for this use */
    int32_t (*map)(uint32_t *bus, uint32_t address, uint32_t bytes, uint32_t direction, uint32_t flags);
    int32_t (*unmap)(uint32_t address, uint32_t bytes, uint32_t direction, uint32_t flags);
};
extern const struct picture_lines_api picture_lines_api;
#endif
