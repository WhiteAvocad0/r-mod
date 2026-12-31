/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef R5_SCOPES_TRACE_H
#define R5_SCOPES_TRACE_H
#include <stdint.h>
/* Declarations, only calculation.
 * Part of --video-menu: two choices for the trace of a diagram, on the page "Trace and Lines".
 *
 *   Attack       the unit counts how many points of the picture fall into a cell, and few points give a dark cell. High and Max make such
 *                cells brighter, so that small bright things in the picture are seen.
 *   Persistence  what a diagram showed fades over the next ones, instead of going at once. Short: each time to a half, gone after 8 diagrams
 *                at most. Long: each time by an eighth, gone after 31 at most. The brighter it was, the longer it stays.
 *
 * The unit can do neither, so this is work of the processor, once for each new diagram. With Normal and Off, as an image starts, it does not touch
 * the diagram at all. */
#define TRACE_ATTACKS 3u
#define TRACE_PERSISTENCES 3u
#define TRACE_PIECE 40u /* words */

struct scopes_trace_state { /* worker */
    uint32_t made;             /* the choice of Attack that "shades" is for, + 1; 0: none yet */
    uint32_t now[TRACE_PIECE]; /* a piece of the new map and of the one before: too large for the stack of the worker */
    uint32_t old[TRACE_PIECE];
    uint8_t shades[256];       /* the count that a cell gets for the one it has */
    /* What the work costs, for a log or a test: nothing here decides anything. Microseconds, with what other tasks did in between. The average is
     * total / runs. All three begin at 0 again when another choice is made */
    uint32_t choice;           /* the one they are for: Attack, and from bit 8 on the eighths of Persistence */
    uint32_t runs, total;      /* both are halved before the sum is too large for a word, so the average stays */
    uint32_t longest;
};
extern struct scopes_trace_state scopes_trace_state;

/* Worker, once for each finished map, before the lines and letters are drawn into it. "map": nobody writes or shows it. "before": the map that is on
 * the screen, only read; 0: none, so nothing fades. A number that is no choice counts as the first one. "line": what a cell of a line or letter holds
 * in both maps, SCOPES_CELL_LINE. */
void scopes_trace_run(volatile uint32_t *map, const volatile uint32_t *before, uint32_t attack, uint32_t persistence, uint32_t line);
#endif
