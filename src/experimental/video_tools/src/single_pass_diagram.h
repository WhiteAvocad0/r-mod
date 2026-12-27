/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_diagram.h: the diagram in 8K MP4 and in 4K at 100 and 120 pictures a second. Opt-in --scopes-fast-modes.
 *
 * In these modes Canon's live view has two outputs, and Canon's waveform unit stays closed (waveform_driver.h). So the diagram comes another way: one small
 * live picture is copied into borrowed memory and counted there by a unit that is free, a "single pass" (single_pass.h). That is done about twelve times a
 * second and not for each picture, so the trace moves in small steps and is a little coarser. On the screen it stands in the same place, with the same
 * settings, lines and colours.
 *
 * scopes.c calls single_pass_diagram_step() at every tick of the worker, also when no diagram is wanted: a part that a count could not give back at once
 * goes back at one of the next ticks. The step decides when to count, how fine, and when to pause. It never touches the hardware by itself.
 *
 * That Canon has closed the live view and opened it again is seen by the looks of each count, which compare its record, its number and its state with those
 * of the look before. scopes_opening.asked does not tell it: in 8K MP4 that number stays the same when the user goes to playback and back.
 *
 * What it must not do: hold up a recording or the live view. A count holds the units for some milliseconds, looks at Canon's own words between its steps,
 * and gives way at once. When counts are refused again and again it leaves the camera alone for three seconds. Nothing here ends for ever: each refusal
 * is followed by a new look. */
#ifndef SINGLE_PASS_DIAGRAM_H
#define SINGLE_PASS_DIAGRAM_H
#include <stdint.h>
#include "scopes.h"

#define SINGLE_PASS_CALM 2u               /* ticks after a change, before the first look */
#define SINGLE_PASS_EVERY 4u              /* ticks from one count to the next: 80 ms */
#define SINGLE_PASS_REFUSED_MOST 5u       /* counts in a row that were no good: then a pause, */
#define SINGLE_PASS_PAUSE 150u            /* 3 s */
#define SINGLE_PASS_HELD_LONG 150u        /* 3 s with a reader that neither ends nor confirms its stop: the menu says so */
#define SINGLE_PASS_STALE 50u             /* ticks without a new diagram, 1 s: the old one goes off the screen */
/* A count with 256 columns holds the units a little longer. When it takes more than 5 ms three times in about 50 counts, or is cut off, this live view gets
 * 160 columns */
#define SINGLE_PASS_LONG_US 5000u
#define SINGLE_PASS_LONG_WORTH 17u
#define SINGLE_PASS_LONG_MOST 34u

/* What a tick has brought */
enum single_pass_news {
    SINGLE_PASS_NOTHING,
    SINGLE_PASS_MAP,                      /* the map that was given is complete */
    SINGLE_PASS_LATE                      /* no new diagram for a second: an old one says nothing any more */
};

/* Which part has said no last, in "why" below and in the row in Canon's log. The lower bits: the number in single_pass_look.h, single_pass_machine.h, or
 * single_pass_area.h */
#define SINGLE_PASS_WHY_CHECK 0x100u      /* the long look: enum pass_why */
#define SINGLE_PASS_WHY_COUNT 0x200u      /* a count was refused: enum pass_refused; bits 16 and up: enum pass_why */
#define SINGLE_PASS_WHY_SPOILED 0x300u    /* a border of the borrowed memory has changed: enum pass_part */

struct single_pass_diagram_state {        /* the worker, but for "stop" */
    uint32_t here;                        /* scopes.c: 1 while the live view has two outputs and the diagram comes from here */
    uint32_t state;                       /* enum single_pass_course */
    uint32_t wait;                        /* ticks until the next look or count */
    uint32_t without;                     /* ticks in which a diagram was wanted and none came */
    uint32_t refused;                     /* counts in a row */
    uint32_t lines;                       /* of the small live picture; 0: not known yet */
    uint32_t narrow, slow;                /* 1: 160 columns; how much speaks for it */
    uint32_t why, place, found;           /* the last no, which word of the look it was, and what it held. 0 after a good count */
    uint32_t result, open;                /* of the last count: enum pass_result; what is still open, bits PASS_OPEN_..., 0: nothing */
    uint32_t held;                        /* ticks in which the reader alone was open, up to SINGLE_PASS_HELD_LONG */
    uint32_t maps, held_us;               /* good counts since the start of the camera; how long the last one had the units */
    volatile uint32_t stop;               /* Canon's display task: another live view begins, a count that has not started does not start any more */
};
enum single_pass_course { SINGLE_PASS_LOOKING, SINGLE_PASS_COUNTING, SINGLE_PASS_CLOSING };
extern struct single_pass_diagram_state single_pass_diagram_state;

/* scopes.c: a live view with two outputs has begun */
void single_pass_diagram_begin(void);
/* One tick. "wanted" 0: no diagram now. "fresh" 1: something has changed since the last tick, the diagram, the page or the recording, so the look begins
 * anew. "map": a map that is not on the screen; it is written only during the call. @return enum single_pass_news */
uint32_t single_pass_diagram_step(uint32_t wanted, uint32_t fresh, const struct scopes_plan *plan, volatile uint32_t *map);
/* Canon's display task (waveform_open_driver.c): it prepares a live view */
void single_pass_diagram_stop(void);
/* The longest time that the interrupts of a core were off for a count, in microseconds */
uint32_t single_pass_diagram_longest(void);
#endif
