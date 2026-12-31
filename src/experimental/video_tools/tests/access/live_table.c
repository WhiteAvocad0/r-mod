/* SPDX-License-Identifier: GPL-2.0-or-later */
/* So that each test of live_table.c begins as after a start of the camera, when its table is not made yet. */
#include <live_table.c>

void live_table_forget(void);
void live_table_forget(void)
{
    built = 0u;
}
