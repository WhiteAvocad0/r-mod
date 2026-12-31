/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_CALM_EDGES_CANON_H
#define R5_CALM_EDGES_CANON_H
#include <stdint.h>
#include "../../../r5_221/canon_names.h"
/* What --calm-edges reads of Canon's memory in more than one of its files. Only reads: nothing here changes a word of Canon's. */
#ifdef OBSERVER_FIRMWARE
#define CE_READ(address) (*(const volatile uint32_t *)(uintptr_t)(address))
#else
uint32_t ce_host_read(uint32_t address); /* the test's camera */
#define CE_READ(address) ce_host_read(address)
#endif

static inline uint32_t ce_clock(void) { return ~CE_READ(CANON_MICROSECOND_TIMER); }
static inline uint32_t ce_byte(uint32_t word, uint32_t at) { return CE_READ(word) >> (8u * at) & 0xFFu; }
/* Two numbers of the lens; the high half is its model */
static inline uint32_t ce_lens_number(void)
{
    return (CE_READ(CANON_LENS_NUMBERS) & 0xFFFF0000u) | (CE_READ(CANON_LENS_NUMBERS + 4u) & 0xFFFFu);
}
/* Movie mode, and movie cropping in the low byte: together they say how large the picture is */
static inline uint32_t ce_mode(void) { return CE_READ(CANON_DRIVE_MODE) << 8 | ce_byte(CANON_MOVIE_CROPPING, 3u); }
static inline uint32_t ce_lens_there(void) { return ce_byte(CANON_LENS_THERE, 1u); }
/* The memory of the sensors may be read only while Canon has it switched on */
static inline uint32_t ce_sensors_on(void) { return CE_READ(CANON_MOTION_CLOCK) == 1u && !CE_READ(CANON_MOTION_ASLEEP); }
#define CE_ENHANCED 4u /* CANON_DIGITAL_IS */
#define CE_RECORDS 3u  /* CANON_RECORDING_STATE */
#endif
