/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation, in the memory of a finished diagram. Of Canon's it reads the clock alone, to measure its own time.
 * Attack and Persistence of a diagram (scopes_trace.h).
 *
 * No memory for an older diagram is needed: the map that is on the screen still holds it, already faded once more for each map since.
 *
 * The processor's cache does not hold the maps, so each access is a way to the memory and back. Therefore a map is read in pieces, and a piece in
 * which nothing changes is not written. */
#include "scopes.h"
#include "scopes_trace.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* A cell has 10 bits, packed without gaps: 2 bits that stay as they are, then 8 bits with the count. 16 cells fill five words exactly, so in each
 * such group the cells lie in the same way. */
#define GROUP 5u /* words */
#define GROUP_BITS 160u
#define CELL_BITS 10u
#define COUNT_AT 2u
_Static_assert(TRACE_PIECE % GROUP == 0u && SCOPES_MAP_BYTES % (4u * TRACE_PIECE) == 0u, "whole groups, whole pieces");

struct scopes_trace_state scopes_trace_state;
#define S scopes_trace_state

/* One step for each doubling of the count, from 1 to 128, and Attack begins some steps higher. A count is never made darker, so 255 stays 255 and
 * more points are never darker than fewer. */
CODE static void make_shades(uint32_t attack)
{
    static const uint8_t brightness[] DATA = {43u, 64u, 86u, 107u, 129u, 150u, 165u, 179u};
    static const uint8_t higher[TRACE_ATTACKS] DATA = {0u, 2u, 4u};
    const uint32_t highest = sizeof brightness - 1u;
    if (S.made == attack + 1u)
        return;
    S.shades[0] = 0u;
    for (uint32_t count = 1u; count < sizeof S.shades; ++count) {
        const uint32_t step = 31u - (uint32_t)__builtin_clz(count) + higher[attack];
        const uint32_t bright = brightness[step < highest ? step : highest];
        S.shades[count] = (uint8_t)(attack && bright > count ? bright : count);
    }
    S.made = attack + 1u;
}

/* Not 0: one of these 16 cells has a count. The masks leave the two other bits of each cell out. */
CODE static uint32_t has_counts(const uint32_t *w)
{
    return (w[0] & 0x3FCFF3FCu) | (w[1] & 0xCFF3FCFFu) | (w[2] & 0xF3FCFF3Fu) | (w[3] & 0xFCFF3FCFu) | (w[4] & 0xFF3FCFF3u);
}

/* The 8 bits from this one on. From place 25 of a word on they go on in the next one */
CODE static uint32_t count_at(const uint32_t *w, uint32_t bit)
{
    const uint32_t at = bit >> 5, place = bit & 31u;
    return (w[at] >> place | (place > 24u ? w[at + 1u] << (32u - place) : 0u)) & 255u;
}

/* 16 cells: the new count, or what is left of the old one when that is brighter. "keep": how many eighths are left. The lines of the old map do not
 * fade: they are drawn into each map anew, and a line that moved or was switched off would leave a shadow. The trace of a spot does not fade either:
 * a weaker 255 would be a count, with the colour of the other trace. */
CODE static void write_group(uint32_t *now, const uint32_t *old, uint32_t keep, uint32_t line)
{
    for (uint32_t bit = COUNT_AT; bit < GROUP_BITS; bit += CELL_BITS) {
        const uint32_t count = count_at(now, bit), was = count_at(old, bit);
        const uint32_t fresh = S.shades[count], left = was == SCOPES_CELL_SECOND || was == line ? 0u : was * keep >> 3;
        const uint32_t bright = left > fresh ? left : fresh, at = bit >> 5, place = bit & 31u;
        const uint32_t change = count ^ (bright | (bright == line)); /* 0x60 becomes 0x61, or the next map would take this trace for a line. 255 stays */
        now[at] ^= change << place;
        if (place > 24u)
            now[at + 1u] ^= change >> (32u - place);
    }
}

/* 1: at least one word of the piece is another one now, or can be */
CODE static uint32_t change_piece(uint32_t keep, uint32_t line)
{
    uint32_t changed = 0u;
    for (uint32_t i = 0u; i < TRACE_PIECE; i += GROUP)
        if (has_counts(S.now + i) | has_counts(S.old + i)) {
            write_group(S.now + i, S.old + i, keep, line);
            changed = 1u;
        }
    return changed;
}

/* "from": the timer before the work. It counts down, also through 0 */
CODE static void note_time(uint32_t choice, uint32_t from)
{
    const uint32_t took = from - scopes_api.read(CANON_MICROSECOND_TIMER);
    if (S.choice != choice) {
        S.choice = choice;
        S.runs = S.total = S.longest = 0u;
    }
    if (took > 0xFFFFFFFFu - S.total) {
        S.runs >>= 1;
        S.total >>= 1;
    }
    if (took > 0xFFFFFFFFu - S.total)
        return; /* half an hour for one diagram: the timer was set anew */
    S.runs += 1u;
    S.total += took;
    S.longest = took > S.longest ? took : S.longest;
}

CODE void scopes_trace_run(volatile uint32_t *map, const volatile uint32_t *before, uint32_t attack, uint32_t persistence, uint32_t line)
{
    static const uint8_t eighths[TRACE_PERSISTENCES] DATA = {0u, 4u, 7u};
    const uint32_t lift = attack < TRACE_ATTACKS ? attack : 0u;
    const uint32_t keep = before && persistence < TRACE_PERSISTENCES ? eighths[persistence] : 0u;
    if (!lift && !keep)
        return; /* the map stays as the unit has written it, and costs no time */
    const uint32_t from = scopes_api.read(CANON_MICROSECOND_TIMER);
    make_shades(lift);
    for (uint32_t at = 0u; at < SCOPES_MAP_BYTES / 4u; at += TRACE_PIECE) {
        for (uint32_t i = 0u; i < TRACE_PIECE; ++i)
            S.now[i] = map[at + i];
        for (uint32_t i = 0u; i < TRACE_PIECE; ++i)
            ((volatile uint32_t *)S.old)[i] = keep ? before[at + i] : 0u; /* volatile: the image has no memset */
        if (change_piece(keep, line))
            for (uint32_t i = 0u; i < TRACE_PIECE; ++i)
                map[at + i] = S.now[i];
    }
    note_time(lift | keep << 8, from);
}
