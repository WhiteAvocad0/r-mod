/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_FALSE_COLOR_CANON_H
#define R5_FALSE_COLOR_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for false color, for the level unit of a display. The camera's table is in level_ranges_driver.c; a test puts in its own. */
/* The bindings to the camera, in level_ranges_driver.c, the only file here that works on the unit */
struct false_color_api {
    uint32_t (*read)(uint32_t address);
    uint32_t (*core)(void);  /* which core of the processor runs this: 0 or 1 */
    uint32_t (*quiet)(void); /* no interrupts on this core, for one read or one call; the answer is for loud() */
    void (*loud)(uint32_t before);
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed */
    /* Canon's functions of the unit. 0: done; 1: refused, because the display is off or a number is out of range */
    uint32_t (*set_range)(uint32_t display, uint32_t range, uint32_t mode, uint32_t direction, uint32_t c, uint32_t width,
                          uint32_t from, uint32_t to);
    uint32_t (*set_colour)(uint32_t display, uint32_t range, uint32_t y, uint32_t cb, uint32_t cr);
    uint32_t (*range_on)(uint32_t display, uint32_t range, uint32_t on);
};
extern const struct false_color_api false_color_api;
#endif
