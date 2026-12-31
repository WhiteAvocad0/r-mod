/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: lets the waveform unit write into memory. Without this Canon refuses its map. Part of --scopes (waveform_driver.h).
 *
 * Canon has five lists, one for each memory window, with the numbers of all parts of the camera that use the window, in the order
 * of their priority: two numbers in each word. On the EOS R5 the writer of the waveform unit is in none of them. In the copy it
 * stands in window 2. The entries behind it move one place, up to the first free one, so nobody drops out.
 *
 * The copy is made in the camera from the lists of the firmware that runs; the image holds none of Canon's.
 *
 * Canon gets the list with the writer only while a diagram is chosen, else its own one. Neither is ever changed: Canon asks here which one, right
 * before it loads its lists. It loads them only when its memory configuration becomes another one (CANON_MEMORY_CONFIG): when the movie live view
 * gives way to the menu, playback or photo mode, and when it comes back. So a choice made in the menu counts when the menu closes. A live view that
 * only opens anew, as for another movie size, keeps the lists that are loaded. While they are without the writer the driver of the unit gives it no
 * address (may_write() in waveform_driver.c), so there is no diagram, and nothing goes wrong. */
#include "scopes.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define IN_IMAGE __attribute__((section(".resident_data")))
#else
#define CODE
#define IN_IMAGE
#endif

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

#define WINDOW_2_FIRST 100u     /* the lists of windows 1 and 2 have 100 entries, those of windows 3 to 5 have 73 */
#define WINDOW_2_END 200u
#define BEFORE 0x8Du   /* the writer goes between these two numbers */
#define WRITER 0x46u
#define AFTER 0x48u
#define FREE 0x17Fu
#define MAIN_BYTES 0x03F00000u /* from the start of Canon's main program to the end of its ROM */

/* In the initialized part: the hook of one word may only lead there */
IN_IMAGE uint32_t scopes_lists[SCOPES_LISTS_WORDS] = {0u};

/* Canon's own list of window 2. In the initialized part too: it is written before the program of R Mod has begun */
IN_IMAGE uint32_t scopes_canons_list = 0u;

CODE static uint32_t entry_read(uint32_t n)
{
    return scopes_lists[n / 2u] >> (16u * (n % 2u)) & 0xFFFFu;
}

CODE static void entry_write(uint32_t n, uint32_t number)
{
    const uint32_t shift = 16u * (n % 2u);
    scopes_lists[n / 2u] = (scopes_lists[n / 2u] & ~(0xFFFFu << shift)) | number << shift;
}

/* CRC-32 of the copy as zlib counts it. Bit by bit: it runs once at the start. */
CODE static uint32_t lists_crc32(void)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0u; i < 4u * SCOPES_LISTS_WORDS; ++i) {
        crc ^= scopes_lists[i / 4u] >> (8u * (i % 4u)) & 0xFFu;
        for (uint32_t bit = 0u; bit < 8u; ++bit)
            crc = (crc >> 1) ^ ((0u - (crc & 1u)) & 0xEDB88320u);
    }
    return ~crc;
}

/* Puts the writer into window 2. 0: there is no such place, and nothing was written. */
CODE static uint32_t writer_add(void)
{
    uint32_t at = 0u, empty = 0u;
    /* First only look. A list that has the writer already, or AFTER twice, is another one. */
    for (uint32_t n = WINDOW_2_FIRST; n < WINDOW_2_END; ++n) {
        const uint32_t number = entry_read(n);
        if (number == WRITER || (number == AFTER && at))
            return 0u;
        if (number == AFTER)
            at = n;
        if (number == FREE && at && !empty)
            empty = n;
    }
    if (at <= WINDOW_2_FIRST || !empty || entry_read(at - 1u) != BEFORE)
        return 0u;
    /* From the free place backwards, so that no entry is lost before it has moved */
    for (uint32_t n = empty; n > at; --n)
        entry_write(n, entry_read(n - 1u));
    entry_write(at, WRITER);
    return 1u;
}

CODE uint32_t scopes_lists_prepare(void)
{
    /* The word that the hook will replace. In Canon's own page it leads to the lists. */
    const uint32_t canon = word(CANON_HOOK_MEMORY_LISTS);
    if ((canon & 3u) || canon < CANON_MAIN_START || canon - CANON_MAIN_START > MAIN_BYTES - 4u * SCOPES_LISTS_WORDS)
        return 0u;
    for (uint32_t i = 0u; i < SCOPES_LISTS_WORDS; ++i)
        scopes_lists[i] = word(canon + 4u * i);
    scopes_canons_list = canon + 2u * WINDOW_2_FIRST;
    /* The sum before the change is that of Canon's own lists */
    return lists_crc32() == CANON_MEMORY_LISTS_CRC32 && writer_add();
}

/* From memory_right_hook.S, on Canon's task that opens or closes the live view. Configurations 1 and 2 have the lists that were copied, 0 and 3 have
 * others, without a place for the writer. */
CODE uint32_t scopes_list_of_window_2(uint32_t configuration, uint32_t list)
{
    if (configuration != 1u && configuration != 2u)
        return list;
    return scopes_chosen() ? list : scopes_canons_list;
}
