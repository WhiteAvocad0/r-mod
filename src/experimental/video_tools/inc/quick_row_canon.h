/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_QUICK_ROW_CANON_H
#define R5_QUICK_ROW_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the quick row. The camera's table is in quick_row.c; a test puts in its own. */
struct quick_row_api {
    uint32_t (*read)(uint32_t address);
    unsigned (*active)(void); /* root_native.c root_mod_active: the boot checks passed */
    void (*log)(uint32_t button, uint32_t look, uint32_t contact); /* one row for each press */
    void (*post)(uint32_t event_class, uint32_t code, uint32_t zero, uint32_t one); /* Canon's: a key for its GUI */
    void (*handle)(const uint32_t *slot); /* Canon's function behind the hook, for one event {class, code, two arguments}; only on the task of the hook */
};
extern const struct quick_row_api quick_row_api;
#endif
