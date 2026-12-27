/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: reads and writes the ranges of the level unit (level_ranges_driver.h). It writes only through Canon's own functions.
 *
 * Canon switches a display off with the interrupts of core 0 off: first the three bits that say "on", then the clocks of its units. Then nobody may
 * read a register there. So each read and each call here asks for the bits with the interrupts of core 0 off too, and Canon has to wait until it is
 * done. The worker lives on core 0. */
#include "level_ranges_driver.h"
#ifdef OBSERVER_FIRMWARE
#include "this_core.h"
#include "root_native.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define NEXT_DISPLAY 0x10000u /* from the registers of the rear screen to those of the viewfinder */
#define UNIT_ON 0x80000000u
/* What Canon's function wants for a range beside its levels. Mode 2 also tells our ranges from those of the highlight alert */
#define RANGE_MODE 2u
#define RANGE_DIRECTION 0u
#define RANGE_C 1u
#define RANGE_WIDTH 7u
#define DISPLAY_CORE 0u /* where Canon switches the displays on and off */

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
const struct false_color_api false_color_api DATA = {
    native_read,
    native_core,
    native_quiet,
    native_loud,
    root_mod_active,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_LEVEL_UNIT_SET_RANGE,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_LEVEL_UNIT_SET_COLOUR,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t))CANON_LEVEL_UNIT_RANGE_ON,
};
#endif

CODE static uint32_t word(uint32_t address)
{
    return false_color_api.read(address);
}

/* Not 0: this display is on. This word can always be read. Canon's functions ask the same before they write, and refuse when it is off. */
CODE uint32_t level_ranges_lit(uint32_t display)
{
    return word(CANON_DISPLAY_BLOCK + display * NEXT_DISPLAY) & 7u;
}

/* 1: this display is on, and stays on while the interrupts of this core are off */
CODE static uint32_t held_lit(uint32_t display)
{
    return false_color_api.core() == DISPLAY_CORE && level_ranges_lit(display);
}

/* These bits of one register of the unit, or "dark" when it cannot be read now */
CODE static uint32_t unit_bits(uint32_t address, uint32_t display, uint32_t bits, uint32_t dark)
{
    const uint32_t before = false_color_api.quiet();
    const uint32_t value = held_lit(display) ? word(address + display * NEXT_DISPLAY) & bits : dark;
    false_color_api.loud(before);
    return value;
}

CODE uint32_t level_ranges_run(uint32_t display)
{
    return unit_bits(CANON_LEVEL_UNIT, display, UNIT_ON, 0u);
}

/* Of the first word of range 0: is it on, and whose is it? */
CODE uint32_t level_ranges_first(uint32_t display)
{
    return unit_bits(CANON_LEVEL_UNIT_RANGES, display, LEVEL_RANGE_ON | LEVEL_RANGE_MODE, LEVEL_RANGES_DARK);
}

/* The question and one call of Canon's in one piece. Only one, so that the camera's interrupts wait no longer than that. */
CODE static uint32_t set_levels(uint32_t display, uint32_t range, const struct false_range *levels)
{
    const uint32_t before = false_color_api.quiet();
    const uint32_t refused = !held_lit(display) || false_color_api.set_range(display, range, RANGE_MODE, RANGE_DIRECTION, RANGE_C, RANGE_WIDTH,
                                                                             levels->from, levels->to);
    false_color_api.loud(before);
    return refused;
}

CODE static uint32_t set_colour(uint32_t display, uint32_t range, const struct level_colour *colour)
{
    const uint32_t before = false_color_api.quiet();
    const uint32_t refused = !held_lit(display) || false_color_api.set_colour(display, range, colour->y, colour->cb, colour->cr);
    false_color_api.loud(before);
    return refused;
}

CODE static uint32_t set_on(uint32_t display, uint32_t range, uint32_t on)
{
    const uint32_t before = false_color_api.quiet();
    const uint32_t refused = !held_lit(display) || false_color_api.range_on(display, range, on);
    false_color_api.loud(before);
    return refused;
}

/* The range is switched on last, so that it never comes with a wrong colour. Nothing is written after a refusal. */
CODE uint32_t level_range_paint(uint32_t display, uint32_t range, const struct false_range *levels, const struct level_colour *colour)
{
    return set_levels(display, range, levels) || set_colour(display, range, colour) || set_on(display, range, 1u);
}

CODE uint32_t level_range_off(uint32_t display, uint32_t range)
{
    return set_on(display, range, 0u);
}
