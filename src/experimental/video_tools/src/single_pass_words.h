/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_words.h: words of the camera, and structures without a C library.
 *
 * An image is linked without a C library, and for "= {0}" or "=" of a larger structure the compiler calls one. So the two loops here do it. */
#ifndef SINGLE_PASS_WORDS_H
#define SINGLE_PASS_WORDS_H
#include <stdint.h>

/* A word of memory or a register. In the camera it is read in place: a look has more than a hundred of them, part of it with the interrupts off */
#ifdef OBSERVER_FIRMWARE
#define WORD(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define BARRIER() __asm__ volatile("dmb" : : : "memory") /* what was written before is there before what is written after, for the other core too */
#else
#define WORD(address) (single_pass_api.read(address))
#define BARRIER() ((void)0)
#endif

typedef volatile uint32_t pass_any_word __attribute__((may_alias)); /* volatile: else the compiler makes a call of the loop again */

/** @brief All words of a structure to 0. @param target begins at a multiple of 4. @param bytes a multiple of 4 */
static inline void single_pass_words_clear(void *target, uint32_t bytes)
{
    pass_any_word *words = target;
    for (uint32_t i = 0; i < bytes / 4u; i++)
        words[i] = 0u;
}

/** @brief All words of a structure into another one of the same kind. Both begin at a multiple of 4. @param bytes a multiple of 4 */
static inline void single_pass_words_copy(void *target, const void *source, uint32_t bytes)
{
    pass_any_word *to = target;
    const pass_any_word *from = source;
    for (uint32_t i = 0; i < bytes / 4u; i++)
        to[i] = from[i];
}

/* Can this pointer of Canon's be followed? @return 1: a word address in RAM, and so many bytes from it on are RAM too */
static inline uint32_t single_pass_is_ram(uint32_t address, uint32_t bytes)
{
    uint32_t first = address < 0x80000000u ? (address & 0x40000000u) + 0x4000u : 0x80000000u;
    uint32_t end = address < 0x80000000u ? (address & 0x40000000u) + 0x40000000u : 0xBF000000u;
    return !(address & 3u) && address >= first && address < end && bytes <= end - address;
}
#endif
