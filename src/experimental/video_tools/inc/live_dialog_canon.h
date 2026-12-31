/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_LIVE_DIALOG_CANON_H
#define R5_LIVE_DIALOG_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for a dialog over the live picture. The camera's table is in live_dialog.c; a test puts in its own. */
typedef void (*live_dialog_call)(uint32_t time, uint32_t request);
typedef uint32_t (*live_dialog_handler)(uint32_t dialog, uint32_t context, uint32_t event, uint32_t value, uint32_t argument);
struct live_dialog_api {
    uint32_t (*read)(uint32_t address);
    void (*write)(uint32_t address, uint32_t value);
    void (*log)(uint32_t number, uint32_t asked, uint32_t dialog, uint32_t why, uint32_t made); /* one row */
    /* Canon's functions */
    uint32_t (*count)(uint32_t queue, uint32_t *messages); /* 0: good */
    uint32_t (*timer)(uint32_t ms, live_dialog_call run, live_dialog_call cancelled, uint32_t request); /* odd or 0: refused */
    uint32_t (*create)(uint32_t zero, uint32_t zero2, live_dialog_handler event, uint32_t number, uint32_t context); /* the same */
    void (*pass_keys)(uint32_t dialog, uint32_t zero);
    void (*place)(uint32_t dialog, uint32_t display);
    void (*show)(uint32_t dialog);
    void (*draw)(uint32_t dialog);
    void (*destroy)(uint32_t dialog);
};
extern const struct live_dialog_api live_dialog_api;
#endif
