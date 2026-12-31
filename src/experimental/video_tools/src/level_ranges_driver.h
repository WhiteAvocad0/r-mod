/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: the level unit of a display, which paints ranges of brightness over the picture on its way to the screen. Canon's zebra uses it. Part of
 * --false-color (false_color.h), which decides which range gets which levels and which colour. */
#ifndef R5_LEVEL_RANGES_DRIVER_H
#define R5_LEVEL_RANGES_DRIVER_H
#include "false_color.h"

/* Of the first word of a range */
#define LEVEL_RANGE_ON 0x80000000u
#define LEVEL_RANGE_MODE 0x30000000u /* 0 when Canon's highlight alert has set the range, */
#define LEVEL_RANGE_OURS 0x20000000u /* and this when R Mod has */
#define LEVEL_RANGES_DARK 1u         /* instead of these bits: the display has just gone off, so the word was not read */

/* Y, Cb, Cr: ITU-R BT.709, 8 bits, narrow range. In words, so that they are loaded and not built */
struct level_colour {
    uint32_t y, cb, cr;
};

/* display: 0 rear screen, 1 viewfinder. The registers are read and written only while the display is lit; Canon can switch it off at any moment. From
 * the worker task only, which runs on core 0 */
uint32_t level_ranges_lit(uint32_t display);   /* not 0: this display is on */
uint32_t level_ranges_run(uint32_t display);   /* not 0: Canon has the unit on at this picture, so the user has switched the zebra on */
uint32_t level_ranges_first(uint32_t display); /* LEVEL_RANGE_ON and LEVEL_RANGE_MODE of range 0, or LEVEL_RANGES_DARK */
/* Not 0: refused, by Canon's functions or because the display is off */
uint32_t level_range_paint(uint32_t display, uint32_t range, const struct false_range *levels, const struct level_colour *colour);
uint32_t level_range_off(uint32_t display, uint32_t range);
#endif
