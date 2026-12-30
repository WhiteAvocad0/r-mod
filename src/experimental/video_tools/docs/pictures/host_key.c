/* SPDX-License-Identifier: GPL-2.0-or-later */
/* For the pictures of the user guide, on a computer: the key to the colours of false color, as host_camera.c has the rest. */
#include "false_color_key.c"
#include "guide_camera.h"

uint32_t guide_key(void) /* into guide_items, and its colours into the table */
{
    const uint32_t view[LIVE_VIEW_WORDS] = {0u};
    return write_key(view);
}
