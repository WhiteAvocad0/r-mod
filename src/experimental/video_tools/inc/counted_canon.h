/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_COUNTED_CANON_H
#define R5_COUNTED_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the diagrams that the processor makes, beside what scopes_canon.h has. The camera's table is in counted.c; a test puts
 * in its own. */
struct counted_api {
    /* One row in Canon's log at each change: R5CD K=kind W=why V=where Canon has its count */
    void (*log)(uint32_t kind, uint32_t why, uint32_t value);
};
extern const struct counted_api counted_api;
#endif
