/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Only calculation. single_pass_machine.c: what comes next during one count, see single_pass_machine.h.
 *
 * Only numbers go in and out: a step and an event make the next step. No hardware, no memory of Canon's, no time and no hidden state, so a test on the PC
 * can go through every state with every event. "open" is the heart of it: a list of all that has to be given back. Whatever goes wrong, the way back
 * goes through this list in a fixed order, and REST is reached only when it is empty.
 */
#include "single_pass_machine.h"

/* The close cannot go on: hold what is open and look again later. Each break doubles the good looks that it takes. After a proof that failed the close
 * is done once more: the proof only reads, alone it would fail for ever */
static void single_pass_machine_hold(struct pass_step *step, enum pass_result result, enum pass_state broken_off)
{
    uint32_t wanted = step->looks_wanted ? 2u * step->looks_wanted : PASS_LOOKS_FIRST;
    step->state = PASS_STATE_HELD;
    step->broken_off = broken_off == PASS_STATE_PROVE ? PASS_STATE_CLOSE : broken_off;
    step->result = result;
    step->refused = PASS_REFUSED_NOT;
    step->looks = 0u;
    step->looks_wanted = wanted < PASS_LOOKS_MOST ? wanted : PASS_LOOKS_MOST;
}

/* On the way back: goes on where the list of what is open says. The hardware first, then semaphore and power, the area last. A semaphore whose return
 * failed holds up the power alone: the area goes back, and then it is held until the semaphore is ours again */
static void single_pass_machine_way_back_find(struct pass_step *step)
{
    uint32_t open = step->open;           /* the first line that fits is the next thing to do; after it this function is asked again */
    if (open & PASS_OPEN_HARDWARE)
        step->state = PASS_STATE_CLOSE;
    else if (open & PASS_OPEN_SEMAPHORE || (open & PASS_OPEN_POWER && !(open & PASS_OPEN_SEMAPHORE_LOST)))
        step->state = PASS_STATE_UNLOCK;
    else if (open & PASS_OPEN_AREA)
        step->state = open & PASS_OPEN_PROOF ? PASS_STATE_ONES : PASS_STATE_RETURN;
    else if (open & (PASS_OPEN_POWER | PASS_OPEN_SEMAPHORE_LOST))
        single_pass_machine_hold(step, step->result, PASS_STATE_UNLOCK);
    else
        step->state = open & PASS_OPEN_QUESTION ? PASS_STATE_GRANT_OWED : PASS_STATE_REST;
}

/* Ends a count that has not started and turns to the way back */
static void single_pass_machine_refuse(struct pass_step *step, enum pass_refused refused)
{
    step->result = PASS_RESULT_REFUSED;
    step->refused = refused;
    single_pass_machine_way_back_find(step);
}

/* The semaphore is ours. When its last return had failed, this success says that Canon had it back, or gives it to us now: nothing is lost any more */
static void single_pass_machine_locked_note(struct pass_step *step)
{
    step->open |= PASS_OPEN_SEMAPHORE;
    step->open &= ~(uint32_t)PASS_OPEN_SEMAPHORE_LOST;
}

/* A part that we have open is somebody else's. What was on its way up is closed when it goes on, a running count is stopped. In HELD the good looks
 * begin anew */
static void single_pass_machine_taken_note(struct pass_step *step)
{
    enum pass_state broken_off = step->state;
    if (step->state == PASS_STATE_HELD)
        step->looks = 0u;
    if (!(step->open & PASS_OPEN_HARDWARE) || step->state == PASS_STATE_HELD || step->state == PASS_STATE_RETURN || step->state == PASS_STATE_ONES)
        return;                           /* ONES and RETURN with a part open: HELD comes back by itself, no unit is written in between */
    /* The numbers of the states follow the course of a count: below RUN nothing has been started, so there is nothing to stop */
    if (step->state < PASS_STATE_RUN)
        broken_off = PASS_STATE_CLOSE;
    else if (step->state == PASS_STATE_RUN || step->state == PASS_STATE_MEMORY)
        broken_off = PASS_STATE_STOP;
    single_pass_machine_hold(step, PASS_RESULT_TAKEN, broken_off);
}

/* A wish to stop. Before the start it is a no. After it the count may finish: that is shorter than any warning */
static void single_pass_machine_stop_note(struct pass_step *step, enum pass_refused refused)
{
    if (step->state > PASS_STATE_REST && step->state < PASS_STATE_RUN)
        single_pass_machine_refuse(step, refused);
}

/* Events that can come in any state. @return 1: it was one of them */
static int single_pass_machine_common_note(struct pass_step *step, enum pass_event event)
{
    switch (event) {
    case PASS_EVENT_TAKEN:
        single_pass_machine_taken_note(step);
        return 1;
    case PASS_EVENT_EXTRA_END:
        step->doubt = step->state == PASS_STATE_REST ? PASS_DOUBT_BEFORE : PASS_DOUBT_NEW;
        return 1;
    case PASS_EVENT_STOP_WANTED:
        single_pass_machine_stop_note(step, PASS_REFUSED_STOPPED);
        return 1;
    case PASS_EVENT_LIVE_VIEW_ENDS:
        single_pass_machine_stop_note(step, PASS_REFUSED_CUT);
        return 1;
    case PASS_EVENT_POWER_OFF:
        step->power_off = 1u;
        step->looks = 0u;
        single_pass_machine_stop_note(step, PASS_REFUSED_STOPPED);
        return 1;
    case PASS_EVENT_POWER_BACK:
        step->power_off = 0u;
        return 1;
    default:
        return 0;
    }
}

/* REST: an order leads out of it, but not while the camera switches off. A grant that nobody expects goes back too */
static void single_pass_machine_rest_leave(struct pass_step *step, enum pass_event event)
{
    if (event == PASS_EVENT_ORDER && !step->power_off)
        *step = (struct pass_step){.state = PASS_STATE_AREA, .open = PASS_OPEN_QUESTION, .doubt = step->doubt};
    if (event == PASS_EVENT_GRANTED) {
        step->open = PASS_OPEN_AREA;
        step->state = PASS_STATE_RETURN;
    }
}

/* AREA and GRANT_OWED: the answer about the area. A late one goes back at once. A question that Canon has not taken gets no answer */
static void single_pass_machine_area_advance(struct pass_step *step, enum pass_event event)
{
    int wanted = step->state == PASS_STATE_AREA;
    if (event == PASS_EVENT_GRANTED) {
        step->open = PASS_OPEN_AREA;
        step->state = wanted ? PASS_STATE_PICTURE : PASS_STATE_RETURN;
    } else if (wanted && (event == PASS_EVENT_NO || event == PASS_EVENT_LIMIT)) {
        if (event == PASS_EVENT_NO)
            step->open = 0u;
        single_pass_machine_refuse(step, PASS_REFUSED_NOT_FREE);
    } else if (!wanted && event == PASS_EVENT_ANSWER_LOST) {
        step->open = 0u;                  /* should it come after all, it goes back as a grant that nobody expects */
        step->state = PASS_STATE_REST;
    }
}

/* LOOK: notes what was taken, so that only that is given back. Without power and semaphore no unit is touched */
static void single_pass_machine_look_advance(struct pass_step *step, enum pass_event event)
{
    const uint32_t both = PASS_OPEN_POWER | PASS_OPEN_SEMAPHORE;
    if (event == PASS_EVENT_POWERED) {
        step->open |= PASS_OPEN_POWER;
    } else if (event == PASS_EVENT_LOCKED) {
        single_pass_machine_locked_note(step);
    } else if (event == PASS_EVENT_DONE && (step->open & both) == both) {
        step->state = PASS_STATE_EMPTY;
    } else if (event == PASS_EVENT_DONE || event == PASS_EVENT_NO || event == PASS_EVENT_LIMIT) {
        single_pass_machine_refuse(step, PASS_REFUSED_NOT_FREE);
    }
}

/* PICTURE, EMPTY, LOOK_AGAIN, SET: the way up. PICTURE says its no with a reason, single_pass_machine_picture_refuse(). With the start all parts are open, whatever was reported before */
static void single_pass_machine_way_up_advance(struct pass_step *step, enum pass_event event)
{
    if (event == PASS_EVENT_DONE) {
        if (step->state == PASS_STATE_SET)
            step->open |= PASS_OPEN_HARDWARE;
        step->state++;                    /* the states of the way up stand one behind the other */
    } else if (event == PASS_EVENT_NO) {
        single_pass_machine_refuse(step, PASS_REFUSED_NOT_FREE);
    } else if (event == PASS_EVENT_LIMIT) {
        single_pass_machine_refuse(step, PASS_REFUSED_CUT);
    }
}

/* RUN: both ends came, or the time is over and the count has to be stopped */
static void single_pass_machine_run_advance(struct pass_step *step, enum pass_event event)
{
    if (event == PASS_EVENT_DONE) {
        step->result = PASS_RESULT_GOOD;
        step->state = PASS_STATE_CLOSE;
    } else if (event == PASS_EVENT_LIMIT) {
        step->result = PASS_RESULT_REFUSED;
        step->refused = PASS_REFUSED_CUT;
        step->state = PASS_STATE_STOP;
    }
}

/* STOP, CLOSE, PROVE: only the proof takes the hardware off the list. Without the semaphore none of them is ever done */
static void single_pass_machine_close_advance(struct pass_step *step, enum pass_event event)
{
    int done = event == PASS_EVENT_DONE, locked = !!(step->open & PASS_OPEN_SEMAPHORE);
    if (event == PASS_EVENT_NO || event == PASS_EVENT_LIMIT || (done && !locked)) {
        single_pass_machine_hold(step, PASS_RESULT_STUCK, step->state);
    } else if (done) {
        if (step->state == PASS_STATE_PROVE)
            step->open &= ~(uint32_t)PASS_OPEN_HARDWARE;
        step->state++;                    /* STOP, CLOSE, PROVE, UNLOCK stand one behind the other */
    }
}

/* STOP: beside what it has in common with the close, it may ask the memory about the writer, and after that it needs the semaphore anew. A writer that
 * did not answer changes no state: but from this moment on the area owes a proof that nobody writes into it any more, whatever comes next */
static void single_pass_machine_stop_advance(struct pass_step *step, enum pass_event event)
{
    if (event == PASS_EVENT_SILENT) {
        step->state = PASS_STATE_MEMORY;
    } else if (event == PASS_EVENT_LOCKED) {
        single_pass_machine_locked_note(step);
    } else if (event == PASS_EVENT_UNANSWERED) {
        if (step->open & PASS_OPEN_AREA)
            step->open |= PASS_OPEN_PROOF;
    } else {
        single_pass_machine_close_advance(step, event);
    }
}

/* The hardware is closed. Is the map of this count used? Not after an emptying that was not clean; the first clean count after it ends the doubt */
static void single_pass_machine_map_decide(struct pass_step *step)
{
    single_pass_machine_way_back_find(step);
    if (step->result != PASS_RESULT_GOOD)
        return;
    /* In doubt an emptying may have run while this picture was counted: then a part of it is missing in the map, and nothing would show that */
    if (step->doubt == PASS_DOUBT_NONE) {
        step->state = PASS_STATE_MAP;
        return;
    }
    step->result = PASS_RESULT_REFUSED;
    step->refused = PASS_REFUSED_DOUBT;
    if (step->doubt == PASS_DOUBT_BEFORE)
        step->doubt = PASS_DOUBT_NONE;
}

/* The semaphore goes back, in UNLOCK, MEMORY and HELD. @return 1: the event was about it */
static int single_pass_machine_semaphore_note(struct pass_step *step, enum pass_event event)
{
    if ((event != PASS_EVENT_UNLOCKED && event != PASS_EVENT_UNLOCK_FAILED) || !(step->open & PASS_OPEN_SEMAPHORE))
        return 0;
    step->open &= ~(uint32_t)PASS_OPEN_SEMAPHORE;
    if (event == PASS_EVENT_UNLOCK_FAILED)
        step->open |= PASS_OPEN_SEMAPHORE_LOST;
    return 1;
}

/* MEMORY: the stop goes on, whatever the memory has shown, also when it could not be read */
static void single_pass_machine_memory_advance(struct pass_step *step, enum pass_event event)
{
    if (single_pass_machine_semaphore_note(step, event))
        return;
    if (event == PASS_EVENT_DONE)
        step->state = PASS_STATE_STOP;
}

/* UNLOCK: first the semaphore, then the power. Without a good return of the semaphore the power stays for now, but the area goes back: nothing writes into it */
static void single_pass_machine_unlock_advance(struct pass_step *step, enum pass_event event)
{
    if (single_pass_machine_semaphore_note(step, event)) {
        if (step->open & PASS_OPEN_SEMAPHORE_LOST) {
            step->result = PASS_RESULT_STUCK;
            step->refused = PASS_REFUSED_NOT;
            single_pass_machine_way_back_find(step);
        }
    } else if (event == PASS_EVENT_DONE && !(step->open & PASS_OPEN_SEMAPHORE)) {
        step->open &= ~(uint32_t)PASS_OPEN_POWER;
        single_pass_machine_map_decide(step);
    }
}

/* MAP. A border that is painted over makes the map worthless and is a fault. One that could not be read makes it worthless too, but is none. The area
 * goes back all the same, for the hardware was proven closed */
static void single_pass_machine_map_leave(struct pass_step *step, enum pass_event event)
{
    if (event == PASS_EVENT_LIMIT) {
        single_pass_machine_refuse(step, PASS_REFUSED_UNREAD);
    } else if (event == PASS_EVENT_NO || event == PASS_EVENT_DONE) {
        if (event == PASS_EVENT_NO)
            step->result = PASS_RESULT_STUCK;
        step->state = PASS_STATE_RETURN;
    }
}

/* RETURN: the area is Canon's again. Mostly nothing is open now. When it went back before the reader was closed, the reader is held on as before */
static void single_pass_machine_rest_enter(struct pass_step *step, enum pass_event event)
{
    if (event != PASS_EVENT_DONE)
        return;
    step->open &= ~(uint32_t)(PASS_OPEN_AREA | PASS_OPEN_PROOF);
    if (step->open & PASS_OPEN_HARDWARE) {
        step->state = PASS_STATE_HELD;
        return;
    }
    single_pass_machine_way_back_find(step);
    if (step->state == PASS_STATE_REST && step->doubt == PASS_DOUBT_NEW)
        step->doubt = PASS_DOUBT_BEFORE;
}

/* HELD: the area goes back as soon as the writer is closed, after its proof when it owes one. What else is open only reads, or is not at the memory at all */
static void single_pass_machine_area_give(struct pass_step *step)
{
    if (step->open & PASS_OPEN_AREA && !(step->open & (PASS_OPEN_WRITER | PASS_OPEN_SEMAPHORE)))
        step->state = step->open & PASS_OPEN_PROOF ? PASS_STATE_ONES : PASS_STATE_RETURN;
}

/* HELD: counts good looks in a row; when there are enough and the semaphore is ours again, the close goes on where it broke off. A semaphore that came
 * when it was not wanted any more is noted too, so that it goes back. One whose return had failed is taken anew in the same way */
static void single_pass_machine_held_advance(struct pass_step *step, enum pass_event event)
{
    if (single_pass_machine_semaphore_note(step, event))
        return;
    /* The semaphore came: go on, if it is still wanted. A bad look sets the row back to 0. A good one counts, but only while the semaphore is Canon's and the
     * camera does not switch off */
    if (event == PASS_EVENT_LOCKED) {
        if (single_pass_machine_may_resume(step))
            step->state = step->broken_off;
        single_pass_machine_locked_note(step);
    } else if (event == PASS_EVENT_LOOK_BAD || step->power_off || step->open & PASS_OPEN_SEMAPHORE) {
        step->looks = 0u;
    } else if (event == PASS_EVENT_LOOK_GOOD && step->looks < step->looks_wanted) {
        step->looks++;
    }
}

/* The events that belong to one state only */
static void single_pass_machine_state_advance(struct pass_step *step, enum pass_event event)
{
    switch (step->state) {
    case PASS_STATE_REST:
        single_pass_machine_rest_leave(step, event);
        break;
    case PASS_STATE_AREA:
    case PASS_STATE_GRANT_OWED:
        single_pass_machine_area_advance(step, event);
        break;
    case PASS_STATE_LOOK:
        single_pass_machine_look_advance(step, event);
        break;
    case PASS_STATE_PICTURE:
    case PASS_STATE_EMPTY:
    case PASS_STATE_LOOK_AGAIN:
    case PASS_STATE_SET:
        single_pass_machine_way_up_advance(step, event);
        break;
    case PASS_STATE_RUN:
        single_pass_machine_run_advance(step, event);
        break;
    case PASS_STATE_MEMORY:
        single_pass_machine_memory_advance(step, event);
        break;
    case PASS_STATE_STOP:
        single_pass_machine_stop_advance(step, event);
        break;
    case PASS_STATE_CLOSE:
    case PASS_STATE_PROVE:
        single_pass_machine_close_advance(step, event);
        break;
    case PASS_STATE_UNLOCK:
        single_pass_machine_unlock_advance(step, event);
        break;
    case PASS_STATE_MAP:
        single_pass_machine_map_leave(step, event);
        break;
    case PASS_STATE_ONES:
        if (event == PASS_EVENT_DONE || event == PASS_EVENT_AREA_WANTED)
            step->state = PASS_STATE_RETURN;
        break;
    case PASS_STATE_RETURN:
        single_pass_machine_rest_enter(step, event);
        break;
    default:
        single_pass_machine_held_advance(step, event);
        break;
    }
}

struct pass_step single_pass_machine_advance(struct pass_step now, enum pass_event event)
{
    struct pass_step step = now;
    if (!single_pass_machine_common_note(&step, event))
        single_pass_machine_state_advance(&step, event);
    if (now.state == PASS_STATE_EMPTY && step.state != PASS_STATE_EMPTY && step.state != PASS_STATE_LOOK_AGAIN)
        step.doubt = PASS_DOUBT_NEW;      /* the emptying may still run: its end would look like that of the next one */
    return step;
}

struct pass_step single_pass_machine_picture_refuse(struct pass_step now, enum pass_refused why)
{
    struct pass_step step = now;
    if (step.state == PASS_STATE_PICTURE)
        single_pass_machine_refuse(&step, why);
    return step;
}

struct pass_step single_pass_machine_part_open(struct pass_step now, uint32_t part)
{
    struct pass_step step = now;
    if (step.state == PASS_STATE_EMPTY || step.state == PASS_STATE_LOOK_AGAIN || step.state == PASS_STATE_SET)
        step.open |= part & PASS_OPEN_HARDWARE;
    return step;
}

struct pass_step single_pass_machine_part_close(struct pass_step now, uint32_t part)
{
    struct pass_step step = now;
    if (step.state != PASS_STATE_HELD || !(step.open & PASS_OPEN_HARDWARE))
        return step;
    step.open &= ~(part & PASS_OPEN_HARDWARE);
    if (step.open & PASS_OPEN_HARDWARE)
        single_pass_machine_area_give(&step);
    else
        single_pass_machine_way_back_find(&step);
    return step;
}

int single_pass_machine_may_resume(const struct pass_step *step)
{
    /* The looks count only while the semaphore is Canon's and the camera does not switch off */
    return step->state == PASS_STATE_HELD && step->looks >= step->looks_wanted;
}

int single_pass_machine_is_waiting(const struct pass_step *step)
{
    return step->state == PASS_STATE_REST || step->state == PASS_STATE_GRANT_OWED || step->state == PASS_STATE_HELD || step->state == PASS_STATE_ONES;
}
