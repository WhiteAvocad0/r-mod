/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CANON_HISTOGRAM_CANON_H
#define R5_CANON_HISTOGRAM_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* Declarations, no hardware.
 * What comes from outside for taking Canon's histogram away. The camera's table is in canon_histogram.c; a test puts in its own. */
struct canon_histogram_api {
    void (*show)(uint32_t on); /* Canon's: shows or hides the dialog, and draws */
};
extern const struct canon_histogram_api canon_histogram_api;
#endif
