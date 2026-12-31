/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_FALSE_COLOR_H
#define R5_FALSE_COLOR_H
#include <stdint.h>
#include "false_color_canon.h"
#include "video_tools.h"
/* Declarations. The hardware is behind level_ranges_driver.h, the files here decide and calculate.
 * Opt-in --false-color: six colours over the live picture in movie mode that show its exposure. They are only on the
 * camera's screens, never in a movie and not on HDMI.
 *
 * The camera's hardware does the work. Behind the picture of each display stands a unit that compares every point with
 * eight ranges of brightness and paints a range in its colour. Canon's zebra uses two of the ranges (6 and 7). R Mod
 * gives the six free ones (0 to 5) their levels and colours. It reads no picture, copies none and draws nothing.
 *
 *   R5_FALSE_COLOR   on which displays, chosen when the image is built: sum of FALSE_COLOR_REAR and FALSE_COLOR_FINDER. With --video-menu only the
 *                    value at the start: the row "Show on" of the page False Color has the same sum
 *
 * The switch in the camera is Canon's own menu item Zebra: with it Canon switches the unit on or off at every picture.
 * R Mod only reads that word, so the choice is Canon's, is kept by Canon after power off, and works as always: with the
 * zebra off, the unit paints nothing, whatever the ranges hold.
 *
 * No hook. The worker (sound_worker.c, every 20 ms) looks what the camera shows (false_color_step) and writes the ranges
 * through Canon's own functions when something has changed. On every way out it switches the six ranges off again.
 *
 * Changed in the camera: ranges 0 to 5 of the unit, until the next power off at the latest. Nothing is stored. */
#define FALSE_COLOR_REAR 1u
#define FALSE_COLOR_FINDER 2u

/* ---- which brightness gets which colour (false_color_levels.c): numbers only ---- */
/* From dark to bright; also the numbers of the ranges in the unit */
enum { FALSE_PURPLE, FALSE_BLUE, FALSE_GREEN, FALSE_PINK, FALSE_YELLOW, FALSE_RED, FALSE_RANGES };
struct false_range {
    uint16_t from, to; /* 12 bits; both belong to the range */
};
/* The six ranges for a picture. gamma: Canon's number for its curve; clip: its brightest code of 10 bits, 65535 for none. */
void false_color_levels(uint32_t gamma, uint32_t clip, struct false_range range[FALSE_RANGES]);
#ifdef R5_VIDEO_MENU
/* The same for what was chosen in the menu. FALSE_COLOR_AUTO: the curve of the picture. The others: always this curve, also over a picture that was made
 * with another one, whose brightest code says nothing about it then. Any other number counts as FALSE_COLOR_AUTO. */
enum { FALSE_COLOR_AUTO, FALSE_COLOR_STANDARD, FALSE_COLOR_LOG_3, FALSE_COLOR_PQ };
void false_color_levels_chosen(uint32_t choice, uint32_t gamma, uint32_t clip, struct false_range range[FALSE_RANGES]);
#endif

/* ---- when the colours are there (false_color.c) ---- */
struct false_color_state {
    uint32_t used[2];       /* for each display: ranges of ours can be in the unit */
    volatile uint32_t complete[2]; /* by display, 1: all six are in, as "range" says. The key to the colours reads it on another task */
    uint32_t refused, wait; /* refusals of Canon's functions in a row, ticks until the next try */
    uint32_t alert_word;    /* first word of range 0 at the last look, and */
    uint32_t alert_still;   /* for how many ticks it has not changed while Canon's highlight alert is said to be on */
    struct false_range range[FALSE_RANGES];
};
extern struct false_color_state false_color_state;
#endif
