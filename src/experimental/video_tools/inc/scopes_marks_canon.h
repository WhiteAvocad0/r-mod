/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SCOPES_MARKS_CANON_H
#define R5_SCOPES_MARKS_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for the marks in the live picture that belong to a diagram. The camera's table is in scopes_marks.c; a test puts in its own. */
struct scopes_marks_api { /* Canon's functions for the objects on the layer of the AF frames. "object": the address of its place in the table */
    uint32_t (*make)(uint32_t kind); /* returns that address, or 7: no place or no object of this kind is free */
    void (*set)(uint32_t object, uint32_t property, uint32_t value);
    void (*show)(uint32_t object, uint32_t visible);
};
extern const struct scopes_marks_api scopes_marks_api;
#endif
