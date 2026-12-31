/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Canon's functions and memory, through single_pass_door.h. single_pass_fetch.c: one piece out of the borrowed memory, see single_pass_fetch.h.
 */
#include "single_pass_fetch.h"
#include "single_pass_door.h"

#define TRIES 3u
#define TRIES_APART_MS 10u                /* one tick */

/* Another word for each try. The first cannot be in a map; the others are own choices that a picture is unlikely to hold beside each other */
static const uint32_t marks[TRIES] = {PASS_FETCH_NO_MAP, 0xC39A5E71u, 0x1D68F3B4u};

/* Before the copy, so that old content cannot pass for new */
static void single_pass_fetch_mark(uint32_t *buffer, uint32_t bytes, uint32_t mark)
{
    for (uint32_t word = 0; word < bytes / 4u; word++)
        buffer[word] = mark;
}

/* Is every word that must be new another one than the mark? @return PASS_FETCH_GOOD, or PASS_FETCH_MISSED with the place of the first that is not */
static struct pass_fetched single_pass_fetch_compare(const uint32_t *buffer, uint32_t bytes, uint32_t mark, uint32_t first, uint32_t new_bytes)
{
    uint32_t place = first;               /* in its row. The camera has no divide instruction, and a map has only 128 rows */
    while (place >= PASS_FETCH_ROW_BYTES)
        place -= PASS_FETCH_ROW_BYTES;
    for (uint32_t word = 0; word < bytes / 4u; word++) {
        if (place < new_bytes && buffer[word] == mark)
            return (struct pass_fetched){PASS_FETCH_MISSED, (int32_t)(word * 4u)};
        place = place + 4u < PASS_FETCH_ROW_BYTES ? place + 4u : 0u;
    }
    return (struct pass_fetched){PASS_FETCH_GOOD, 0};
}

struct pass_fetched single_pass_fetch_piece(uint32_t *buffer, uint64_t source, uint32_t bytes, uint32_t first, uint32_t new_bytes)
{
    /* Mark, copy, look whether every mark is gone. "Done" of the engine alone does not prove that the processor sees the new bytes. After a failure one tick
     * of pause and another mark, at most three times in all */
    struct pass_fetched fetched = {PASS_FETCH_GOOD, 0};
    for (uint32_t attempt = 0; attempt < TRIES; attempt++) {
        if (attempt)
            single_pass_door_sleep(TRIES_APART_MS);
        single_pass_fetch_mark(buffer, bytes, marks[attempt]);
        fetched = single_pass_door_memory_read(buffer, source, bytes);
        if (fetched.step == PASS_FETCH_GOOD)
            fetched = single_pass_fetch_compare(buffer, bytes, marks[attempt], first, new_bytes);
        if (fetched.step == PASS_FETCH_GOOD || fetched.step == PASS_FETCH_RIGHT)
            break;                        /* without its right the engine is not asked again: the live view is over */
    }
    return fetched;
}
