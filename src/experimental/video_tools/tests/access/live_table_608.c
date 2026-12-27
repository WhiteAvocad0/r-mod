/* SPDX-License-Identifier: GPL-2.0-or-later */
/* live_table.c as on a firmware on which Canon has fewer dialogs: 608 as on 1.8.1, where 2.2.1 has 621 */
#include "live_dialog.h"
#undef CANON_DIALOG_COUNT
#define CANON_DIALOG_COUNT 608u
#include "live_table.c"
