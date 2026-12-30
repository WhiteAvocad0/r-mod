/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SCOPES_CANON_H
#define R5_SCOPES_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the diagrams: the waveform unit, its layer, and the memory for the maps. The camera's table is in waveform_driver.c; a test puts in its own. */
/* The memory of the maps: four of them, one is shown, one waits, one is written and one is free, so a map on the screen is never
 * written. With two displays the free one is the last map of the other display,
 * which may still be on its layer. Half a map before and behind each stays empty. */
#define SCOPES_MAPS 4u
#define SCOPES_MAP_BYTES (640u * 128u)
#define SCOPES_MAP_SPACE (SCOPES_MAP_BYTES / 2u)
#define SCOPES_MAP_LOW(n) (CANON_SCOPE_MAPS - CANON_MEMORY_WINDOW_2 + SCOPES_MAP_SPACE + (n) * (SCOPES_MAP_BYTES + SCOPES_MAP_SPACE))
#define SCOPES_MAP_HIGH 2u /* memory window 2 */

/* The bindings to the camera, in waveform_driver.c */
struct scopes_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    uint32_t (*core)(void);   /* which core of the processor runs this: 0 or 1 */
    uint32_t (*quiet)(void);  /* no interrupts on this core, for a few instructions or one call; the answer is for loud() */
    void (*loud)(uint32_t before);
    void (*log)(const uint32_t *words); /* one row with SCOPES_LOG_WORDS numbers */
    volatile uint32_t *(*map)(uint32_t n); /* where the processor finds this map */
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed */
    void (*to_core)(uint32_t core); /* binds the task that calls it to a core, 0 or 1. Only from a task, with the interrupts on */
    /* Canon's functions of the unit */
    void (*on_done)(void (*done)(uint32_t argument), uint32_t argument);
    void (*area)(const uint32_t *area);
    void (*levels)(const uint32_t *levels);
    void (*matrix)(uint32_t unit, const uint32_t *matrix);
    void (*spot)(uint32_t select, const uint32_t *edges);
    void (*line)(uint32_t line);
    void (*start)(const uint32_t *map); /* map: cells of a line, 0, address low, high, 0, 0; all 0 stops the unit */
    /* and of its layer. 0: done; else refused, and nothing has changed */
    int (*colour)(const uint32_t *colour);
    int (*opacity)(uint32_t display, uint32_t opacity);
    int (*show)(const uint32_t *layer);
    /* A layer is seen while nobody hides it. Each who hides has a number of its own. */
    uint32_t (*unhide)(uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too);
    uint32_t (*hide)(uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too);
#ifdef R5_VIDEO_MENU
    uint32_t (*finder_unhide)(uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too); /* the same two for the viewfinder */
    uint32_t (*finder_hide)(uint32_t who, uint32_t layers, uint32_t zero, uint32_t zero_too);
#endif
};
extern const struct scopes_api scopes_api;
#endif
