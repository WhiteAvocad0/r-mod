/* SPDX-License-Identifier: GPL-2.0-or-later */
/* single_pass_read_driver.c with the number of firmware 2.1.0 and older for the last part of the memory that is borrowed. */
#include "single_pass_canon.h"
#undef CANON_MEMORY_AREA_LAST_REGION
#define CANON_MEMORY_AREA_LAST_REGION 223u
#include <single_pass_read_driver.c>
