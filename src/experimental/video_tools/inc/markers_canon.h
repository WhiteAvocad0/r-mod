/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_MARKERS_CANON_H
#define R5_MARKERS_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the framing lines. The camera's table is in markers.c; a test puts in its own. */
struct markers_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed and the mod's pages are mapped */
};
extern const struct markers_api markers_api;
#endif
