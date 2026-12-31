/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_machine.h: what comes next during one count, and what is still open. Pure, no hardware: the part that drives the hardware does what the state
 * says and tells the machine what came of it.
 *
 * Words: the "area" is memory that we borrow from Canon for the picture and the map. The "semaphore" keeps Canon from changing the memory
 * configuration. "Power" is our own entry as a user of the units, so that they keep their clock. "Emptying": the counter clears its own memory.
 *
 * The normal course: REST, AREA, PICTURE, LOOK, EMPTY, LOOK_AGAIN, SET, RUN, CLOSE, PROVE, UNLOCK, MAP, RETURN, REST.
 *
 * A stop has one side way: STOP, MEMORY, STOP. The writer may have finished without a word to us, and only the borrowed memory shows it. That spares a
 * finished writer the question; the way back never depends on it.
 *
 * A writer that was asked to stop and did not answer has not proven that it writes no more. It is closed after some good looks, and then the area itself
 * has to show it: UNLOCK, ONES, RETURN.
 *
 * The reader only reads. When it alone cannot be closed, the area does not wait for it: HELD, RETURN, HELD, with the proof before it when one is owed.
 *
 * When something goes wrong, the way back goes by the list of what is open, never by how far the count had come. The machine stands still in four
 * states only: REST (nothing is open), GRANT_OWED (Canon still owes an answer about the area), HELD (a part could not be closed) and ONES (the area owes
 * its proof). The last three are looked at again at each tick, without an end.
 *
 * Safe state for each result: GOOD and REFUSED: everything is off and given back; after REFUSED Canon may still owe the answer about the area.
 * STUCK and TAKEN: what may still be in use stays, area and power, until the machine is in REST again; nobody starts a count before that. The area
 * goes back as soon as the writer is closed and owes no proof, whatever else is open, also when the return of the semaphore has failed. When somebody
 * waits for it, it goes back without the proof. */
#ifndef SINGLE_PASS_MACHINE_H
#define SINGLE_PASS_MACHINE_H
#include <stdint.h>

/* The order counts: up to PASS_STATE_SET nothing is started yet, and every wish to stop is a plain no */
enum pass_state {
    PASS_STATE_REST,                      /* nothing is open */
    PASS_STATE_AREA,                      /* Canon was asked for the area */
    PASS_STATE_PICTURE,                   /* borders, the picture and its copies into the area */
    PASS_STATE_LOOK,                      /* conditions, power, semaphore, conditions again */
    PASS_STATE_EMPTY,                     /* units on, counter emptied. Every way out but DONE leaves a doubt: the emptying may still run */
    PASS_STATE_LOOK_AGAIN,                /* is the way still free after this wait? */
    PASS_STATE_SET,                       /* numbers of the plan, sources, receivers, and the start. DONE follows directly on the start, before anything
                                           * else is asked: a wish to stop must not meet a count that runs in this state */
    PASS_STATE_RUN,                       /* the picture flows; both ends are awaited */
    PASS_STATE_MEMORY,                    /* core 0 looks whether the writer has put down its whole map. The semaphore is Canon's meanwhile */
    PASS_STATE_STOP,                      /* supply off, reader and writer asked to stop, both answers are awaited. Entered again it asks only a part
                                           * that has not been asked, and an answer that came meanwhile counts. It needs the semaphore */
    PASS_STATE_CLOSE,                     /* resets, receivers out, sources and clocks off: only parts that are open */
    PASS_STATE_PROVE,                     /* does everything really stand? If not, HELD, and then the close once more */
    PASS_STATE_UNLOCK,                    /* semaphore back, then power: only what is open */
    PASS_STATE_MAP,                       /* borders looked at, map copied out */
    PASS_STATE_RETURN,                    /* area back */
    PASS_STATE_GRANT_OWED,                /* no new question to Canon before the old one is answered */
    PASS_STATE_HELD,                      /* semaphore back at once; then only looks, reading alone */
    PASS_STATE_ONES,                      /* the writer is closed, but it never answered: core 0 fills the place of the map with ones and looks
                                           * some ticks later whether all of them still stand. DONE: they do, or somebody waits for the area */
    PASS_STATES
};

/* What came of the work of a state, and what can happen at any time. An event that means nothing in a state changes nothing */
enum pass_event {
    PASS_EVENT_ORDER,                     /* REST: a count is wanted */
    PASS_EVENT_DONE,                      /* the work of this state is complete */
    PASS_EVENT_NO,                        /* it is refused by a word of Canon's own; ask for TAKEN first. AREA: Canon did not even take the question.
                                           * MAP: a border is painted over */
    PASS_EVENT_SILENT,                    /* STOP: the writer has told no end and is not asked yet: the memory may show that it is done */
    PASS_EVENT_UNANSWERED,                /* STOP: the writer was asked and did not answer, the request is taken back. Told at once: the state stays, the area
                                           * owes its proof */
    PASS_EVENT_AREA_WANTED,               /* ONES: somebody waits for the area, so it goes back without the proof */
    PASS_EVENT_LIMIT,                     /* the time for it is over. MAP: a border or a piece could not be read, also not when tried again */
    PASS_EVENT_GRANTED,                   /* the area is ours, also when it comes late or in REST */
    PASS_EVENT_ANSWER_LOST,               /* GRANT_OWED: Canon has no question of ours any more, and no answer has come */
    PASS_EVENT_POWERED,                   /* LOOK: our power is in */
    PASS_EVENT_LOCKED,                    /* LOOK, STOP, HELD: the semaphore is ours */
    PASS_EVENT_UNLOCKED,                  /* UNLOCK, MEMORY, HELD: Canon has the semaphore again */
    PASS_EVENT_UNLOCK_FAILED,             /* UNLOCK, MEMORY, HELD: Canon reports a fault for its return. There is no second return, it is taken anew later */
    PASS_EVENT_LOOK_GOOD,                 /* HELD: what is open could be closed now */
    PASS_EVENT_LOOK_BAD,                  /* HELD: not yet, or the semaphore could not be had */
    PASS_EVENT_TAKEN,                     /* a word of a part that we have open is no longer ours: from now on no write. For other parts it means nothing */
    PASS_EVENT_EXTRA_END,                 /* the counter has reported one more end of an emptying than expected */
    PASS_EVENT_STOP_WANTED,               /* from outside: clip, menu, scope off */
    PASS_EVENT_LIVE_VIEW_ENDS,
    PASS_EVENT_POWER_OFF,                 /* the camera switches off */
    PASS_EVENT_POWER_BACK,                /* it does not after all */
    PASS_EVENTS
};

/* Bits of pass_step.open: what has to be given back or closed. A part of the hardware counts as open from its first touch on, and only
 * then: what was not touched is not written on the way back either, for Canon may have it */
enum pass_open {
    PASS_OPEN_QUESTION = 1 << 0,          /* for the area, not answered */
    PASS_OPEN_AREA = 1 << 1,
    PASS_OPEN_POWER = 1 << 2,
    PASS_OPEN_SEMAPHORE = 1 << 3,
    PASS_OPEN_READER = 1 << 4,
    PASS_OPEN_PORT = 1 << 5,
    PASS_OPEN_CUTTER = 1 << 6,
    PASS_OPEN_SCALER = 1 << 7,
    PASS_OPEN_COUNTER = 1 << 8,
    PASS_OPEN_WRITER = 1 << 9,
    PASS_OPEN_RECEIVERS = 1 << 10,        /* of reader and writer; that of the counter stays and is not listed */
    PASS_OPEN_SEMAPHORE_LOST = 1 << 11,   /* its return reported a fault, nobody knows who has it: stays so until it could be taken anew */
    PASS_OPEN_PROOF = 1 << 12,            /* of the area: a writer that did not answer may still write into it */
    PASS_OPEN_UNITS = PASS_OPEN_READER | PASS_OPEN_PORT | PASS_OPEN_CUTTER | PASS_OPEN_SCALER | PASS_OPEN_COUNTER | PASS_OPEN_WRITER,
    PASS_OPEN_HARDWARE = PASS_OPEN_UNITS | PASS_OPEN_RECEIVERS
};

enum pass_result { PASS_RESULT_NONE, PASS_RESULT_GOOD, PASS_RESULT_REFUSED, PASS_RESULT_STUCK, PASS_RESULT_TAKEN };

/* Why a count was refused. The numbers stay as they are, log rows hold them */
enum pass_refused {
    PASS_REFUSED_NOT,
    PASS_REFUSED_NOT_FREE,                /* the area or a part of the hardware */
    PASS_REFUSED_STOPPED,                 /* somebody wanted it, or the camera switches off */
    PASS_REFUSED_MOVED,                   /* Canon went on to another picture during the copy, and once more during the copy of that one */
    PASS_REFUSED_CUT,                     /* time over, or live view gone */
    PASS_REFUSED_DOUBT,                   /* the count is complete, but an emptying before it was not clean: its map is not used */
    PASS_REFUSED_UNREAD,                  /* the count is complete, but its borders, its map or the lines could not be read. Harmless, it passes */
    PASS_REFUSED_NO_PICTURE,              /* Canon has no whole live picture of 640 columns now */
    PASS_REFUSED_LINES,                   /* the live picture has another number of lines than the order */
    PASS_REFUSED_ADDRESS,                 /* the live picture stands where the copy engine may not or was never seen to read */
    PASS_REFUSED_COPY,                    /* a copy of the live picture was refused */
    PASS_REFUSED_PAINT,                   /* a border or the ones in the place of the map did not get into the memory */
    PASS_REFUSED_AREA                     /* the memory that Canon gave has another window, begin or size than a count needs */
};

enum pass_doubt { PASS_DOUBT_NONE, PASS_DOUBT_BEFORE, PASS_DOUBT_NEW };       /* new: since this count began, it needs one more clean count */

/* Where a count stands. All 0 is REST at the start */
struct pass_step {
    uint32_t open;                        /* bits of enum pass_open */
    enum pass_state state;
    enum pass_state broken_off;           /* HELD: the state in which the close goes on */
    enum pass_result result;              /* of this count, in REST of the last one */
    enum pass_refused refused;
    enum pass_doubt doubt;                /* outlives the count */
    uint32_t power_off;                   /* 1: no new count, and in HELD no register is read */
    uint32_t looks, looks_wanted;         /* HELD: good ones in a row, and how many it takes */
};

#define PASS_LOOKS_FIRST 3u               /* own choice: good looks in a row before a close goes on */
#define PASS_LOOKS_MOST 192u              /* own choice: they double after each break up to this, so that the way back never gets endlessly long */

/** @brief The next step of a count. The caller then does the work of its state.
 *  @param now the step before, @param event what has happened, @return the step after it */
struct pass_step single_pass_machine_advance(struct pass_step now, enum pass_event event);

/** @brief PICTURE: borders and picture are not in the memory. @param why the reason for the answer. @return the step on the way back; in another state
 *  unchanged */
struct pass_step single_pass_machine_picture_refuse(struct pass_step now, enum pass_refused why);

/** @brief EMPTY, LOOK_AGAIN, SET: this part is touched now. Call it before the first write or service of the part.
 *  @param part bits of PASS_OPEN_HARDWARE, others are left alone. @return the step with them; in another state unchanged */
struct pass_step single_pass_machine_part_open(struct pass_step now, uint32_t part);

/** @brief HELD: a unit or the receivers were seen closed (Canon has closed it, or our own close is confirmed). A changed word alone is no proof.
 *  @param part bits of PASS_OPEN_HARDWARE, others are left alone. @return the step without them, and on the way back when it was the last one;
 *  with the writer closed it is on its way to give the area back, also with part 0. Outside of HELD unchanged */
struct pass_step single_pass_machine_part_close(struct pass_step now, uint32_t part);

/** @brief HELD: were enough looks good, may the semaphore be taken again? @return 1 or 0 */
int single_pass_machine_may_resume(const struct pass_step *step);

/** @brief Does the count stand still now, so that the caller gets its answer? @return 1 in REST, GRANT_OWED, HELD and ONES */
int single_pass_machine_is_waiting(const struct pass_step *step);
#endif
