/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware of the picture: which of the two cores of the processor runs this, and its interrupts off for a few instructions. Two drivers use it to
 * ask Canon's hardware and call it in one piece: while a core has its interrupts off, no other task of it runs. */
#ifndef R5_THIS_CORE_H
#define R5_THIS_CORE_H
#include <stdint.h>

#ifdef OBSERVER_FIRMWARE
#define THIS_CORE_CODE __attribute__((section(".resident_text")))
THIS_CORE_CODE static uint32_t native_core(void)
{
    uint32_t v;
    __asm__ volatile("mrc p15,0,%0,c0,c0,5" : "=r"(v));
    return v & 15u;
}
THIS_CORE_CODE static uint32_t native_quiet(void)
{
    uint32_t before;
    __asm__ volatile("mrs %0,cpsr\n cpsid i" : "=r"(before) : : "memory", "cc");
    return before;
}
/* before: the answer of native_quiet(). Interrupts that were off before stay off */
THIS_CORE_CODE static void native_loud(uint32_t before)
{
    __asm__ volatile("msr cpsr_c,%0" : : "r"(before) : "memory", "cc");
}
#endif
#endif
