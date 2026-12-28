/* SPDX-License-Identifier: GPL-2.0-or-later
 * Canon's startup block from the running camera, for images built without a ROM dump. Runs from the loaded autoexec.bin
 * on the boot loader's stack, before the resident part is copied: no static data and no call to any other function.
 *
 * Four steps: compare all code of Canon that this image uses, copy the startup block, put R Mod's branches into the copy,
 * copy the other pieces of Canon's ROM that the image has empty places for. It writes only into the loaded file. So
 * handoff.S can still start Canon's firmware after a 0, whatever step it came from. */
#include "startup_copy.h"

_Static_assert(sizeof(unsigned) == 4 && sizeof(unsigned short) == 2, "ROM words are u32, Thumb units are u16");
#ifdef OBSERVER_FIRMWARE
#define ENTRY_CODE __attribute__((section(".entry_text")))
#else
#define ENTRY_CODE
#endif

#define STARTUP_WORDS 1024u /* 4 KiB */

/* The places of the numbers in facts, as startup_copy.h describes them */
enum { REGIONS, BRANCHES, STARTUP, PIECES, HEAD_WORDS };
enum { REGION_OFFSET, REGION_WORDS, REGION_CHECKSUM, REGION_FACTS };
enum { BRANCH_OFFSET, BRANCH_CANON, BRANCH_OURS, BRANCH_FACTS };
enum { PIECE_OFFSET, PIECE_TO, PIECE_WORDS, PIECE_FACTS };

/* Returns 1 when the block is ready to run, 0 when this camera's code is not the expected one. */
ENTRY_CODE unsigned startup_from_camera(unsigned short *to, const volatile unsigned *rom, const unsigned *facts)
{
    const unsigned regions = facts[REGIONS], branches = facts[BRANCHES], pieces = facts[PIECES];
    const volatile unsigned *startup = rom + facts[STARTUP] / 4u;

    /* 1. Compare every region with its checksum, the same sum as in root_page_checksum and in checksum of feature_contract.py. R
     * Mod calls these functions by address and changes some of them. With other code there, a call would land in the middle
     * of something else, and the camera would hang or worse. The first difference ends it, before anything is written. */
    facts += HEAD_WORDS;
    for (unsigned n = 0u; n < regions; n++, facts += REGION_FACTS) {
        const volatile unsigned *word = rom + facts[REGION_OFFSET] / 4u;
        unsigned sum = 0u;

        for (unsigned i = 0u; i < facts[REGION_WORDS]; i++)
            sum = (sum >> 1 | sum << 31) ^ word[i]; /* rotated right by one bit, then XOR */
        if (sum != facts[REGION_CHECKSUM])
            return 0u;
    }
    /* 2. Copy Canon's startup block, 4 KiB, from the ROM into its empty place in the loaded file. It is read by words, as it was
     * checked, and written by 16-bit Thumb units, the lower half first, as the branches below. */
    for (unsigned i = 0u; i < STARTUP_WORDS; i++) {
        const unsigned word = startup[i];

        to[2u * i] = (unsigned short)word;
        to[2u * i + 1u] = (unsigned short)(word >> 16);
    }
    /* 3. Lead some branches of the copy to R Mod. Before one is replaced, the copy must hold Canon's instruction that the builder
     * expects there. If it does not, offset and block do not belong together, and the new branch would overwrite something else.
     * Earlier branches may be in the copy by then; that does no harm, because after a 0 nobody runs it. */
    for (unsigned n = 0u; n < branches; n++, facts += BRANCH_FACTS) {
        unsigned short *at = to + facts[BRANCH_OFFSET] / 2u;

        if ((at[0] | (unsigned)at[1] << 16) != facts[BRANCH_CANON])
            return 0u;
        at[0] = (unsigned short)facts[BRANCH_OURS];
        at[1] = (unsigned short)(facts[BRANCH_OURS] >> 16);
    }
    /* 4. Copy the other pieces of Canon's ROM into their empty places in the loaded file: tables and structure that R Mod
     * uses next to its own numbers. Every piece lies in a region that step 1 has compared. PIECE_TO counts in bytes from the
     * startup block, backwards by wrapping around; the pointer goes through an integer, so that the wrap is defined. */
    for (unsigned n = 0u; n < pieces; n++, facts += PIECE_FACTS) {
        const volatile unsigned *from = rom + facts[PIECE_OFFSET] / 4u;
        unsigned short *at = (unsigned short *)((__UINTPTR_TYPE__)to + (int)facts[PIECE_TO]);

        for (unsigned i = 0u; i < facts[PIECE_WORDS]; i++) {
            const unsigned word = from[i];

            at[2u * i] = (unsigned short)word;
            at[2u * i + 1u] = (unsigned short)(word >> 16);
        }
    }
    return 1u;
}
