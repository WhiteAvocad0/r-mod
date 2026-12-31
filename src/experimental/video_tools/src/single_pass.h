/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass.h: counts one live picture for a waveform or a vectorscope, beside live view, where the camera has no way of its own (8K, 4K at
 * 100 and 120 pictures a second).
 *
 * Use: call single_pass_check() at each tick until it says PASS_FREE, then order counts one after the other. When a count was not good, call
 * single_pass_all_is_closed() at each tick until it says yes, then check again. When to pause and what the screen says decides the caller.
 * The moment of an order needs no care: when Canon goes on to its next picture while the count copies one, the count takes the next one by itself. So
 * orders may come at any distance, also at a whole number of pictures. PASS_REFUSED_MOVED is left for a camera that goes on twice in a row, which takes
 * a copy that is held up for a whole picture; a pause of any length is right after it.
 *
 * All functions but the last two are called by one task and by nobody else. It is on core 0; for the hardware it goes to core 1 and back. None of them waits for something that may never come. Nothing here
 * needs the camera to be switched off: whatever is held is looked at again at each call, and goes back as soon as that is safe.
 *
 * | Result of a count | Hardware and memory | Who may order again |
 * | --- | --- | --- |
 * | GOOD | off, given back; the map and the wanted lines were handed over whole | the next order |
 * | REFUSED | off, given back, no map; Canon may still owe the answer about the memory | after all_is_closed() says yes |
 * | REFUSED before the picture was in the memory: PASS_REFUSED_MOVED, _NO_PICTURE, _LINES, _ADDRESS, _COPY, _PAINT, _AREA | nothing was touched but the memory, that is given back | the same. "picture" in the answer shows what was found |
 * | REFUSED with PASS_REFUSED_UNREAD: the count is done, but what it wrote could not be read | off, given back; pieces that came do not count | the same. Harmless: a pause is enough |
 * | STUCK: a part did not answer | what may still be in use stays | after all_is_closed() says yes. The memory goes back before that, as soon as the writer is closed and has shown that it writes no more; at once when Canon waits for it |
 * | STUCK with PASS_SPOIL_PAINTED: a border is painted over | off, given back, but a unit has written where it must not: say so | after all_is_closed() says yes |
 * | TAKEN: Canon uses a part of ours | nothing of it is touched any more | after all_is_closed() says yes | */
#ifndef SINGLE_PASS_H
#define SINGLE_PASS_H
#include <stdint.h>
#include "single_pass_area.h"
#include "single_pass_look.h"
#include "single_pass_machine.h"
#include "single_pass_plan.h"

struct single_pass_order {
    struct pass_order count;
    uint32_t *buffer;                     /* lent for the time of the call; begins at a multiple of 32, never 0 */
    uint32_t buffer_bytes;                /* a multiple of 32, at least PASS_BORDER_BYTES */
    pass_take_fn *take;                   /* gets the map in pieces, only during the call; never 0. They count only when the result is GOOD: a later
                                           * piece may not come, then the pieces so far are to be thrown away.
                                           * PASS_RGB and PASS_YPBPR: the last 160 of each 640 bytes of the map mean nothing. The unit does not write
                                           * them, so they may hold anything, also the mark that stands in the buffer before a copy: do not use them */
    void *context;                        /* for take and take_lines */
    const volatile uint32_t *stop;        /* not 0: no start any more. Any task may set it; the word must exist for ever */
    struct pass_lines lines;              /* lines of the counted picture that are wanted too: the same picture as the map. They come after the map and
                                           * do not hold the units any longer. All of them have to be in the picture */
    pass_take_fn *take_lines;             /* gets them as take gets the map; may be 0 when none are wanted */
};

struct single_pass_answer {
    enum pass_result result;
    enum pass_refused refused;
    enum pass_why why;                    /* the condition that said no, PASS_FREE when there was none */
    struct pass_misfit misfit;
    struct pass_spoiled spoiled;          /* PASS_SPOIL_NOT, or why the map of a complete count is worth nothing, and where */
    struct pass_picture_copy picture;     /* which picture of Canon's was looked at and what its copy said, also when that was the reason of a no */
    uint32_t open;                        /* bits of enum pass_open: what is not given back yet */
    uint32_t held_us;                     /* from the opening of the units to the return of the semaphore */
};

/* Our longest times since the camera was switched on, for the first runs on a camera. The first two and the last two are with the interrupts of core 1 off:
 * above 40 us they are too long, for so long Canon's own handlers block that core at most, once in every live picture. The others say where the time of the
 * last look goes; each is the longest of its own, so they need not be from the same start */
struct single_pass_longest {
    uint32_t last_look_us;                /* last look and start of a count */
    uint32_t receivers_out_us;            /* the writer's receivers go out */
    uint32_t look_before_us;              /* reading the words just before with the interrupts on, the table of partners too. Interrupts in between count too */
    uint32_t look_read_us;                /* interrupts off: reading the words again */
    uint32_t look_start_us;               /* interrupts off: comparing them, is the order still wanted, and the start */
    uint32_t writer_ask_us;               /* the question to the writer at a stop, with its answer or the taking back */
    uint32_t claim_us;                    /* is a unit free, and our first writes to it. Interrupts off too */
};

/** @brief The long look before the first count and after each doubt: two looks, at least 100 ms apart. It does not wait between them: call it at each tick.
 *  @return PASS_FREE: counts may be ordered, as long as live view stays as it is now. PASS_WHY_NOT_CHECKED: the second look is not due yet. Else the
 *  first reason: ask again later */
enum pass_why single_pass_check(struct pass_misfit *misfit);

/** @brief Does this work on the camera's firmware? An image for several firmwares can have one on which Canon's numbers for it are not known. Any task, any core
 *  @return 1: yes. 0: no, and then nothing else here may be called; only single_pass_receiver_look() may, it uses none of these numbers */
int single_pass_is_known(void);

/** @brief One whole count, from the memory to the last word given back */
void single_pass_once(const struct single_pass_order *order, struct single_pass_answer *answer);

/** @brief Goes on with what a count has left open, one look for each call. @return 1: nothing is open, a new check may begin */
int single_pass_all_is_closed(void);

/** @brief What the last count still has open, bits PASS_OPEN_... of single_pass_machine.h. The caller's task only. @return 0: nothing */
uint32_t single_pass_open_parts(void);

/** @brief The longest times so far, 0 before the first count. Any task, reads only */
void single_pass_longest_read(struct single_pass_longest *longest);

/** @brief May the opening of Canon's own waveform put its receiver in the place of this one at the counter? Ours stays there between two counts.
 *  Any task, any core. @return 1: it is ours, and no count of ours has anything open that Canon's waveform needs too; a reader that never
 *  answered may still be held. 0: it is somebody else's, or a count may still need it */
int single_pass_may_replace_receiver(uint32_t receiver);

/** @brief The receiver at the counter, as Canon's opening may see it. Any task, any core. @param address where it stands
 *  @return Canon's own one when ours stands there and may be replaced, else what stands there */
uint32_t single_pass_receiver_look(uint32_t address);
#endif
