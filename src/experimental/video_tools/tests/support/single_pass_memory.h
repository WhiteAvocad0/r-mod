// SPDX-License-Identifier: GPL-2.0-or-later
//
// Canon's words in memory and the registers, for the tests of the door to the camera: a small table by address. A word that no test has set reads as
// 0xDEADBEEF and is counted, so a test can say that nothing else of Canon's was read.
#ifndef SINGLE_PASS_MEMORY_H
#define SINGLE_PASS_MEMORY_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void fake_ram_reset(void);
void fake_ram_set(unsigned address, unsigned value);
uint32_t *fake_ram_word(uint32_t address);
extern unsigned fake_ram_unexpected;
extern void (*fake_ram_on_read)(uint32_t address);     // a test may let something happen at a read
extern unsigned door_interrupts_before;                // state of the processor that quiet() finds: bit 7 is 1 when the interrupts were off before
#ifdef __cplusplus
}
#endif
#endif
