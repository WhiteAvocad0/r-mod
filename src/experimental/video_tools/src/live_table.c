/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The table in which Canon's window system finds its dialogs (live_dialog.h), with places for those of R Mod.
 *
 * A dialog is made by its number. One word in the RAM leads to the table: how many there are, then for each of them the way from the start of the
 * table to its description, as a 32-bit sum that may run over. So a table in the RAM can lead to descriptions in the ROM. Canon looks a
 * number up in this one table only. Therefore R Mod's table has all of Canon's too, and its own behind them. How many Canon has depends on the
 * firmware.
 *
 * A number that is not in the table gives an empty dialog and no error, and stops the camera when the user changes the language while that
 * dialog is open. So the word is looked at right before each dialog that R Mod makes, and at every tick while one is open. */
#include "live_dialog.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

#define CANON_MOST 621u /* memory for so many of Canon's: firmware 2.2.1 */
CANON_ASSERT(CANON_DIALOG_COUNT <= CANON_MOST, "all of Canon's dialogs have a place"); /* on another firmware: tools/firmware_tables.py */

uint32_t live_table[1u + CANON_MOST + LIVE_DIALOGS];
static uint32_t built; /* worker only */

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

CODE static uint32_t own(void)
{
    return (uint32_t)(uintptr_t)live_table;
}

/* Once only: Canon's part is in the ROM and never changes. A number of ours leads to a dialog of Canon's until its own is written, so
 * that the table is whole at every moment. */
CODE static void build(void)
{
    if (built)
        return;
    for (uint32_t i = 1u; i < 1u + CANON_DIALOG_COUNT + LIVE_DIALOGS; ++i)
        live_table[i] = CANON_DIALOGS + word(CANON_DIALOGS + 4u * (i <= CANON_DIALOG_COUNT ? i : LIVE_DIALOG_MODEL)) - own();
    live_table[0] = CANON_DIALOG_COUNT + LIVE_DIALOGS;
    built = 1u;
}

CODE uint32_t live_table_in_use(void)
{
    return word(CANON_DIALOG_TABLE) == own();
}

/* Canon writes the word once, when its window system starts; before that it is 0. If Canon ever writes it again, R Mod's table goes in again at
 * the next look. A table that is neither Canon's nor ours is left alone. */
CODE uint32_t live_table_ready(void)
{
    if (live_table_in_use())
        return 1u;
    if (word(CANON_DIALOG_TABLE) != CANON_DIALOGS || word(CANON_DIALOGS) != CANON_DIALOG_COUNT || !live_dialog_model_ok(CANON_DIALOGS))
        return 0u;
    build();
    if (word(CANON_DIALOG_TABLE) != CANON_DIALOGS) /* asked again, because the copy takes a while */
        return 0u;
    BARRIER(); /* the whole table before Canon can find it */
    live_dialog_api.write(CANON_DIALOG_TABLE, own());
    BARRIER(); /* and that before anybody asks for a number of ours */
    return 1u;
}

CODE uint32_t live_table_number(uint32_t owner)
{
    return 1u + CANON_DIALOG_COUNT + owner;
}

CODE void live_table_put(uint32_t owner, const uint32_t *resource)
{
    BARRIER(); /* the whole dialog before the way to it */
    ((volatile uint32_t *)live_table)[live_table_number(owner)] = (uint32_t)(uintptr_t)resource - own();
    BARRIER();
}
