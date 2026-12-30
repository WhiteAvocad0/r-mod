/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Canon's functions and memory, through single_pass_door.h. single_pass_run.c: the course of one count: does what the state of single_pass_machine.c says and tells it what came of it. See single_pass.h.
 *
 * The caller's task does everything. It works on core 0 with the memory, and goes to core 1 for the part with the hardware: there the interrupts of the
 * units are served, and there Canon opens and closes the same units, so that a question and what follows from it can be one piece with the interrupts
 * of one core off.
 *
 * Between two steps the same three questions are asked, in this order: does Canon have a part of ours (TAKEN: no write any more)? Does a word of Canon's
 * own say no (NO: we close)? Does somebody want us to stop?
 */
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_fetch.h"
#include "single_pass_units.h"
#include "single_pass.h"

#define AREA_LIMIT_US 200000u             /* longest wait seen: 3.6 ms */
#define ANSWER_LOST_US 3000000u           /* own choice: after that Canon is asked whether it still has our question for the memory */
#define EMPTY_LIMIT_US 2000u              /* usual: 21 to 24 us */
#define RUN_LIMIT_US 10000u               /* from the opening of the units; longest seen: 6.3 ms */
#define ANSWER_LIMIT_US 1000u             /* of reader and writer to a stop; never seen on a camera */
#define LOOKS_APART_US 100000u
#define LOOKS_TOGETHER_US 1000000u        /* own choice: a first look that is older says nothing about this live view any more */
#define HOME_CORE 0u                      /* where the caller is otherwise */
#define ONES_TICKS 3u                     /* own choice: so many calls between filling the area with ones and looking whether they still stand */
#define BUFFER_STEP 32u

/* What the memory has shown of the writer's work, for the next stop */
enum pass_written { PASS_WRITTEN_UNKNOWN, PASS_WRITTEN_ALL, PASS_WRITTEN_NOT_ALL };

static struct {
    struct pass_step step;
    struct pass_area area;
    struct pass_units units;
    struct pass_known known;
    struct pass_look before, now;         /* the last look of the check, and the newest one */
    struct single_pass_order order;
    struct pass_misfit misfit;
    struct pass_spoiled spoiled;
    struct pass_picture_copy picture;
    enum pass_why why;
    enum pass_written written;            /* good for one stop: a map that was not whole then may be whole later */
    uint32_t checked;                     /* 1: the long look has passed and nothing has spoken against it since */
    uint32_t asked_at;                    /* the question for the memory */
    uint32_t looked, looked_at;           /* 1: the check has taken its first look, and when */
    uint32_t foreign;                     /* a part that was somebody else's when this count wanted it, bit PASS_OPEN_...; 0: none */
    uint32_t emptied;                     /* how many ends of an emptying we have accounted for */
    uint32_t opened_at, held_us;
    uint32_t ones;                        /* ONES: 0: the area has to be filled, else calls since then */
} run;
static uint32_t run_row[PASS_FETCH_ROW_BYTES / 4u] __attribute__((aligned(BUFFER_STEP)));     /* the buffer of the order may be the caller's again when the area is
                                                                                                * looked at */
static volatile uint32_t run_open;                    /* 1: from before the first touch until all is back that Canon's waveform needs too */

/* What has happened, for the machine: only it decides what comes next */
static void single_pass_run_tell(enum pass_event event)
{
    run.step = single_pass_machine_advance(run.step, event);
}

/* The reason goes into the answer, the first one stays */
static void single_pass_run_refuse(enum pass_why why, enum pass_event event)
{
    if (!run.why)
        run.why = why;
    if (why == PASS_WHY_OWN_TRACE)
        run.known.counted = 0u;           /* somebody else has used the reader: the next check begins as before a first count */
    run.checked = 0u;
    single_pass_run_tell(event);
}

/* A time is over: after that the long look has to pass once more */
static void single_pass_run_limit_tell(void)
{
    run.checked = 0u;
    single_pass_run_tell(PASS_EVENT_LIMIT);
}

/* Time since then in us; right also when the clock runs over in between */
static uint32_t single_pass_run_elapsed(uint32_t since)
{
    return single_pass_door_time_read() - since;
}

/* Does the camera switch off? The machine hears of it when it has changed */
static void single_pass_run_power_off_note(uint32_t power_off)
{
    if (!!power_off != run.step.power_off)
        single_pass_run_tell(power_off ? PASS_EVENT_POWER_OFF : PASS_EVENT_POWER_BACK);
}

/* All words of one moment. Whether the camera switches off concerns every state, so the machine hears of it at once. @pre our user of the power is in */
static void single_pass_run_look_read(struct pass_look *look)
{
    single_pass_door_look_read(look);
    single_pass_run_power_off_note(look->power_off);
}

/* The same without a register: for every look while our user of the power is not in, or in which nobody asks for a register */
static void single_pass_run_memory_look_read(struct pass_look *look)
{
    single_pass_door_memory_look_read(look);
    single_pass_run_power_off_note(look->power_off);
}

/* An end of an emptying that nobody waits for any more leaves a doubt about the next map */
static void single_pass_run_extra_ends_note(void)
{
    uint32_t count = single_pass_door_receiver_count(PASS_RECEIVER_COUNTER_EMPTY);
    if (count != run.emptied)
        single_pass_run_tell(PASS_EVENT_EXTRA_END);
    run.emptied = count;
}

/* --- Core 1 --- */

/* Does somebody want us to stop? */
static int single_pass_run_is_stop_wanted(void)
{
    return *run.order.stop != 0u;
}

/* The three questions between two steps. @return 1: go on. 0: the machine has been told why not */
static int single_pass_run_may_go_on(void)
{
    /* A look can change the state by itself, when the camera switches off. So the state of the begin is kept: another one at the end is a no */
    enum pass_state state = run.step.state;
    struct pass_misfit misfit = {0};
    single_pass_run_look_read(&run.now);
    if (!single_pass_units_are_ours(&run.units, &run.now, run.step.open)) {
        single_pass_run_refuse(PASS_WHY_UNITS, PASS_EVENT_TAKEN);
        return 0;
    }
    enum pass_why why = single_pass_look_why_path_lost(&run.now, &run.before, &misfit);
    if (why && run.step.state == state) {
        run.misfit = misfit;
        single_pass_run_refuse(why, PASS_EVENT_NO);
    } else if (single_pass_run_is_stop_wanted()) {
        single_pass_run_tell(PASS_EVENT_STOP_WANTED);
    }
    return run.step.state == state;
}

/* Is a part of ours somebody else's? After a hold, that is after several good looks, a source that is gone does no harm any more.
 * @return 1: it is, the machine knows it */
static int single_pass_run_is_taken(void)
{
    single_pass_run_look_read(&run.now);
    int ours = run.step.looks_wanted ? single_pass_units_may_close(&run.units, &run.now, run.step.open) :
                                       single_pass_units_are_ours(&run.units, &run.now, run.step.open);
    if (ours)
        return 0;
    single_pass_run_refuse(PASS_WHY_UNITS, PASS_EVENT_TAKEN);
    return 1;
}

/* May a count go on, by the words in memory alone? Asked before our user of the power goes in */
static int single_pass_run_may_power(void)
{
    enum pass_state state = run.step.state;
    single_pass_run_memory_look_read(&run.now);
    if (single_pass_run_is_stop_wanted())
        single_pass_run_tell(PASS_EVENT_STOP_WANTED);
    if (run.step.state != state)
        return 0;
    enum pass_why why = single_pass_look_why_memory_refused(&run.now, &run.known, &run.misfit);
    if (why)
        single_pass_run_refuse(why, PASS_EVENT_NO);
    return !why;
}

/* All conditions, while no part of the hardware is ours. @pre our user of the power is in */
static int single_pass_run_is_free(void)
{
    enum pass_state state = run.step.state;
    single_pass_run_look_read(&run.now);
    if (single_pass_run_is_stop_wanted())
        single_pass_run_tell(PASS_EVENT_STOP_WANTED);
    if (run.step.state != state)
        return 0;
    enum pass_why why = single_pass_look_why_refused(&run.now, &run.known, &run.misfit);
    why = why ? why : single_pass_look_why_changed(&run.now, &run.before, &run.misfit);
    if (why)
        single_pass_run_refuse(why, PASS_EVENT_NO);
    return !why;
}

/* LOOK: the words in memory, then our user of the power, then all conditions, then the semaphore and all of them again: time has passed */
static void single_pass_run_begin_check(void)
{
    if (!single_pass_run_may_power())
        return;
    /* From here to UNLOCK our user keeps the units on, so no register is read before this and none after that. The semaphore comes last: Canon waits for it too,
     * so it is held for as short a time as possible. Each step is told to the machine at once, so that a break gives back only what was taken */
    run.opened_at = single_pass_door_time_read();
    if (!single_pass_door_power_user_set(1)) {
        single_pass_run_refuse(PASS_WHY_UNPOWERED, PASS_EVENT_NO);
        return;
    }
    single_pass_run_tell(PASS_EVENT_POWERED);
    if (!single_pass_run_is_free())
        return;
    if (!single_pass_door_configuration_lock()) {
        single_pass_run_refuse(PASS_WHY_SEMAPHORE, PASS_EVENT_NO);
        return;
    }
    single_pass_run_tell(PASS_EVENT_LOCKED);
    if (single_pass_run_is_free())
        single_pass_run_tell(PASS_EVENT_DONE);
}

/* EMPTY: units on, then the counter clears its memory. An old end that comes just now is no end of this one */
static void single_pass_run_empty(void)
{
    /* In this order they are opened. None of them has a source yet, so nothing flows */
    static const uint16_t parts[] = {PASS_OPEN_CUTTER, PASS_OPEN_SCALER, PASS_OPEN_COUNTER, PASS_OPEN_WRITER, PASS_OPEN_PORT, PASS_OPEN_READER};
    int first = single_pass_look_counter_state_find(&run.now, &run.known) != PASS_COUNTER_OF_OURS;
    run.opened_at = single_pass_door_time_read();
    run.foreign = 0u;
    /* A part goes on the list of what is open as soon as it is ours. One that somebody else has never stands there: nothing was written to it, and on the
     * list it would hold the borrowed memory until its owner closes it. Those before it are closed at once */
    for (uint32_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        if (!single_pass_units_part_open(&run.units, parts[i])) {
            run.foreign = parts[i];
            single_pass_run_refuse(PASS_WHY_UNITS, PASS_EVENT_NO);
            return;
        }
        run.step = single_pass_machine_part_open(run.step, parts[i]);
    }
    if (!single_pass_units_counter_receiver_enter(&run.units, first)) {
        single_pass_run_refuse(PASS_WHY_COUNTER_RECEIVER, PASS_EVENT_TAKEN);
        return;
    }
    single_pass_run_extra_ends_note();
    single_pass_units_empty_prepare();
    if (!single_pass_run_may_go_on())
        return;
    /* An end since the preparation is an old one, and the one we wait for would look the same */
    if (single_pass_door_receiver_count(PASS_RECEIVER_COUNTER_EMPTY) != run.emptied) {
        single_pass_run_refuse(PASS_WHY_COUNTER_RECEIVER, PASS_EVENT_NO);
        return;
    }
    /* Start, then wait for the interrupt with a limit. Without sleeping: it takes 21 to 24 us, and a sleep a whole tick */
    single_pass_units_empty_start();
    uint32_t since = single_pass_door_time_read();
    while (single_pass_door_receiver_count(PASS_RECEIVER_COUNTER_EMPTY) == run.emptied)
        if (single_pass_run_elapsed(since) >= EMPTY_LIMIT_US) {
            single_pass_run_limit_tell();
            return;
        }
    run.emptied++;
    single_pass_units_empty_finish();
    single_pass_run_tell(PASS_EVENT_DONE);
}

/* The three questions, and whether Canon's services may put receivers in. @return 1: go on. 0: the machine has been told why not */
static int single_pass_run_may_link(void)
{
    if (!single_pass_run_may_go_on())
        return 0;
    enum pass_why why = single_pass_look_why_services_refused(&run.now, &run.known, &run.misfit);
    if (why)
        single_pass_run_refuse(why, PASS_EVENT_NO);
    return !why;
}

/* LOOK_AGAIN: an emptied counter does not say that the way is still free */
static void single_pass_run_look_again(void)
{
    if (!single_pass_run_may_link())
        return;
    if (run.now.registers.writer_events & WRITER_EVENT_BITS)
        single_pass_run_refuse(PASS_WHY_WRITER, PASS_EVENT_NO);
    else
        single_pass_run_tell(PASS_EVENT_DONE);
}

/* The last look and the start. DONE follows on the start, before anything else */
static void single_pass_run_start(void)
{
    enum pass_start start = single_pass_door_start_if_still_good(&run.now, single_pass_run_is_stop_wanted);
    if (start == PASS_START_DONE) {
        run.units.started = 1u;
        single_pass_run_tell(PASS_EVENT_DONE);
    } else if (!single_pass_run_may_go_on()) {
        return;                           /* the machine has been told why */
    } else if (start == PASS_START_STOP_WANTED) {
        single_pass_run_tell(PASS_EVENT_STOP_WANTED);    /* also when the wish to stop is gone again by now */
    } else {
        single_pass_run_refuse(PASS_WHY_CHANGED, PASS_EVENT_NO);
    }
}

/* SET: numbers, links, a last look, the start */
static void single_pass_run_set(void)
{
    /* Numbers in, and those that could send the writer to a wrong place are read back. Only then sources and receivers */
    single_pass_units_numbers_write(&run.units);
    int good = single_pass_units_numbers_compare(&run.units);
    if (good) {
        run.step = single_pass_machine_part_open(run.step, PASS_OPEN_RECEIVERS);
        good = single_pass_units_link(&run.units);
    }
    if (!good) {
        single_pass_run_refuse(PASS_WHY_UNITS, PASS_EVENT_TAKEN);
        return;
    }
    single_pass_run_extra_ends_note();
    if (!single_pass_run_may_link())
        return;
    if (single_pass_units_has_come(&run.units, PASS_RECEIVER_WRITER_END) ||
        single_pass_units_has_come(&run.units, PASS_RECEIVER_READER_END)) {
        single_pass_run_refuse(PASS_WHY_READER, PASS_EVENT_NO);      /* an end before the start is an old one */
        return;
    }
    if (run.now.registers.reader_status) {
        /* An end or an answer that is still to be served, of an earlier picture: Canon's handler would reset the channel that has just been made ready. The
         * last look compares with this one, so a word that comes later is seen there */
        single_pass_run_refuse(PASS_WHY_READER, PASS_EVENT_NO);
        return;
    }
    single_pass_run_start();
}

/* RUN: both ends. The reader is done before the writer has written its last line, and the writer says nothing about the reader */
static void single_pass_run_await_ends(void)
{
    /* Sleeps until an end comes, and asks the time once in each tick: so the limit holds also when no interrupt comes any more */
    while (!single_pass_units_has_come(&run.units, PASS_RECEIVER_WRITER_END) ||
           !single_pass_units_has_come(&run.units, PASS_RECEIVER_READER_END)) {
        if (single_pass_run_elapsed(run.opened_at) >= RUN_LIMIT_US) {
            single_pass_run_limit_tell();
            return;
        }
        single_pass_door_receiver_wait();
    }
    if (!single_pass_run_is_taken())
        single_pass_run_tell(PASS_EVENT_DONE);
}

/* Before each step of a stop: is the way ours, and has the reader read all without a word to us? Then its interrupt gets some time. After that time a new
 * look decides both questions, for Canon may have taken a part meanwhile. @return 1: go on. 0: the machine has been told why not, nothing was written */
static int single_pass_run_may_stop(void)
{
    if (single_pass_run_is_taken())
        return 0;
    if (!single_pass_units_has_untold_end(&run.units, &run.now, run.step.open))
        return 1;
    single_pass_units_reader_end_await(&run.units);
    if (single_pass_run_is_taken())
        return 0;
    single_pass_units_untold_end_note(&run.units, &run.now);         /* an end that still waits holds the reader alone, the stop goes on */
    return 1;
}

/* The writer has told no end. A finished one might not answer, so before it is asked the memory is looked at. That only spares it the question: when the
 * memory cannot be read it is asked all the same. @param written what the memory has shown since the last stop
 * @return 1: go on. 0: the machine has been told to look at the memory, or to hold */
static int single_pass_run_may_ask_writer(enum pass_written written)
{
    if (!single_pass_units_is_writer_silent(&run.units, run.step.open) || written == PASS_WRITTEN_NOT_ALL)
        return 1;
    if (written == PASS_WRITTEN_UNKNOWN) {
        single_pass_run_tell(PASS_EVENT_SILENT);
        return 0;
    }
    single_pass_units_written_map_note(&run.units);
    return 1;
}

/* An event of the writer that waits before the question: some time to be served, then it is ended. @return 1: go on. 0: somebody has taken a part */
static int single_pass_run_events_settle(void)
{
    uint32_t unasked = run.step.open & ~(run.units.asked | run.units.finished);
    if (!single_pass_units_has_writer_event(&run.now, unasked))
        return 1;
    single_pass_units_old_events_await();
    if (single_pass_run_is_taken())
        return 0;
    single_pass_units_old_events_end(&run.units);
    return 1;
}

/* Cuts the supply and asks who is still at work. @return 0: the machine has been told why not */
static int single_pass_run_stop_begin(enum pass_written written)
{
    if (!single_pass_run_may_stop())
        return 0;
    if (!single_pass_units_supply_cut(&run.units, run.step.open))
        return 1;
    if (!single_pass_run_may_stop())
        return 0;                         /* the reader may have read the rest just now */
    if (!single_pass_run_events_settle() || !single_pass_run_may_ask_writer(written))
        return 0;
    enum pass_why why = single_pass_units_stop_ask(&run.units, run.step.open);
    if (run.units.question == PASS_QUESTION_TAKEN_BACK)
        single_pass_run_tell(PASS_EVENT_UNANSWERED);  /* before anything else is looked at: from now on the area owes its proof */
    if (!why)
        return 1;
    if (!single_pass_run_is_taken())                 /* a new look, it also hears when the camera switches off */
        single_pass_run_refuse(why, PASS_EVENT_NO);  /* held, and asked once more later */
    return 0;
}

/* Waits for the answers. @return 0: the limit is over, one is missing */
static int single_pass_run_answers_await(void)
{
    uint32_t since = single_pass_door_time_read();
    int came = single_pass_units_have_answered(&run.units, run.step.open);
    while (!came && single_pass_run_elapsed(since) < ANSWER_LIMIT_US)
        came = single_pass_units_have_answered(&run.units, run.step.open);
    return came;
}

/* The limit is over. An answer of the writer that Canon's handler has not served is ended now: no request may stand when the semaphore goes back.
 * @return 0: the machine has been told that somebody has the writer now, nothing was written */
static int single_pass_run_request_end(void)
{
    if (single_pass_run_is_taken())
        return 0;
    if (!single_pass_units_has_request(&run.units, run.step.open) || single_pass_units_answer_end(&run.units))
        return 1;
    single_pass_run_refuse(PASS_WHY_WRITER, PASS_EVENT_NO);
    return 0;
}

/* The limit of the answers is over: the reader is silent, or its end still waits for Canon's handler. Everything else is closed all the same, so that the
 * reader alone is held. It only reads, so the area goes back without it. It is the next look that takes the closed parts off the list */
static void single_pass_run_answer_miss(void)
{
    uint32_t others = run.step.open & ~(uint32_t)PASS_OPEN_READER;
    if (others & PASS_OPEN_UNITS)
        (void)single_pass_units_close(&run.units, others);           /* 0: somebody has the writer, the next look sees it */
    single_pass_run_limit_tell();
}

/* A stop that comes back from the memory needs the semaphore anew: Canon has had it meanwhile. @return 0: the machine has been told why not */
static int single_pass_run_semaphore_get(void)
{
    if (run.step.open & PASS_OPEN_SEMAPHORE)
        return 1;
    if (!(run.step.open & PASS_OPEN_SEMAPHORE_LOST) && single_pass_door_configuration_lock()) {
        single_pass_run_tell(PASS_EVENT_LOCKED);
        return 1;
    }
    single_pass_run_refuse(PASS_WHY_SEMAPHORE, PASS_EVENT_NO);
    return 0;
}

/* STOP: the memory is safe after an answer, after an end that came before the supply was cut, or with a map in which no word is left to write. A writer
 * that did not answer is held for some good looks first, and the area has to prove itself after the close */
static void single_pass_run_stop(void)
{
    enum pass_written written = run.written;
    uint32_t owed = run.step.open & PASS_OPEN_PROOF;
    run.written = PASS_WRITTEN_UNKNOWN;
    if (!single_pass_run_semaphore_get() || !single_pass_run_stop_begin(written))
        return;
    int came = single_pass_run_answers_await();
    if (!came) {
        if (!single_pass_run_request_end())
            return;
        came = single_pass_units_have_answered(&run.units, run.step.open);
    }
    if (run.step.open & PASS_OPEN_PROOF & ~owed)
        single_pass_run_limit_tell();                /* the writer was asked in vain just now: first some good looks */
    else if (came)
        single_pass_run_tell(PASS_EVENT_DONE);
    else
        single_pass_run_answer_miss();
}

/* CLOSE: all that is open, as long as it is ours */
static void single_pass_run_close(void)
{
    if (!single_pass_run_is_taken())
        single_pass_run_tell(single_pass_units_close(&run.units, run.step.open) ? PASS_EVENT_DONE : PASS_EVENT_NO);
}

/* Is all closed that this count had open? As a rule the whole way has to stand. Beside a part of somebody else only our own can: there the reader was not
 * open yet, no receiver of ours was in, and nothing had started */
static enum pass_why single_pass_run_why_not_closed(struct pass_misfit *misfit)
{
    uint32_t open = run.step.open & PASS_OPEN_HARDWARE;
    if (!run.foreign)
        return single_pass_look_why_not_closed(&run.now, &run.known, single_pass_units_receivers_gone_find(&run.units, run.step.open), misfit);
    *misfit = (struct pass_misfit){0};
    return single_pass_units_closed_find(&run.units, &run.now, open) == open ? PASS_FREE : PASS_WHY_NOT_CLOSED;
}

/* PROVE: reads only. What the reader holds now is our own trace, but only when it has read a picture */
static void single_pass_run_prove(void)
{
    struct pass_misfit misfit;
    single_pass_run_look_read(&run.now);
    enum pass_why why = single_pass_run_why_not_closed(&misfit);
    if (why) {
        run.misfit = misfit;
        single_pass_run_refuse(why, PASS_EVENT_NO);
        return;
    }
    /* What our count leaves behind in the reader. The next look has to know it, or it would take it for the trace of somebody else */
    run.known.counted = run.units.started;
    run.known.picture_end = run.before.registers.reader_picture_end = run.now.registers.reader_picture_end;
    run.known.sign = run.units.words.reader.colours == READER_COLOURS_SIGNED ? READER_SIGN_SIGNED : READER_SIGN_OFFSET;
    single_pass_run_extra_ends_note();
    single_pass_run_tell(PASS_EVENT_DONE);
}

/* The semaphore goes back once, whatever Canon answers */
static void single_pass_run_semaphore_return(void)
{
    if (run.step.open & PASS_OPEN_SEMAPHORE)
        single_pass_run_tell(single_pass_door_configuration_unlock() ? PASS_EVENT_UNLOCKED : PASS_EVENT_UNLOCK_FAILED);
}

/* UNLOCK: the semaphore, then the power */
static void single_pass_run_unlock(void)
{
    single_pass_run_semaphore_return();
    if (run.step.state != PASS_STATE_UNLOCK)
        return;                           /* its return failed: the power stays until it is ours again */
    run.held_us = single_pass_run_elapsed(run.opened_at);
    (void)single_pass_door_power_user_set(0);
    single_pass_run_tell(PASS_EVENT_DONE);
}

/* Is all closed that Canon's own waveform needs too? What may still be open then is the reader, which only a count uses, with its receiver, and our user
 * of the power. So a reader that never answers does not take the diagrams of all other movie modes away */
static int single_pass_run_is_waveform_free(void)
{
    const uint32_t harmless = PASS_OPEN_READER | PASS_OPEN_RECEIVERS | PASS_OPEN_POWER;
    return run.step.state == PASS_STATE_REST || (run.step.state == PASS_STATE_HELD && !(run.step.open & ~harmless));
}

/* HELD: one look, and none at all while the camera switches off: nobody knows whether the units keep their power then. Parts that are proven closed
 * leave the list. The area goes back as soon as the writer is closed, after its proof when it owes one and nobody waits. When what is left is ours, no
 * new event of the writer waits and that several times in a row, the close goes on */
static void single_pass_run_held_check(void)
{
    single_pass_run_power_off_note((uint32_t)single_pass_door_is_power_off());
    if (run.step.power_off)
        return;
    single_pass_run_look_read(&run.now);
    /* First what is over already: a receiver at the counter that is gone and does no harm, and parts that are closed, by whomever */
    if (single_pass_look_is_counter_harmless(&run.now, &run.known))
        single_pass_units_counter_receiver_forget(&run.units);
    run.step = single_pass_machine_part_close(run.step, single_pass_units_closed_find(&run.units, &run.now, run.step.open));
    if (run.now.memory.waiting)
        single_pass_run_tell(PASS_EVENT_AREA_WANTED);
    if (run.step.state != PASS_STATE_HELD)
        return;
    /* A good look: nothing has moved since the last one, and what is open is still ours. Only then does the count of good looks go up. A reader that is left
     * alone waits for the end of a live view with Canon's own waveform: the proof of its close could not pass beside it */
    int beside = single_pass_run_is_waveform_free() && run.now.outputs.units_in_use & LIVE_UNITS_WAVEFORM;
    int good = !beside && !single_pass_units_late_end_note(&run.units) && !single_pass_units_has_new_event(&run.units, &run.now, run.step.open) &&
               single_pass_units_may_close(&run.units, &run.now, run.step.open);
    single_pass_run_tell(good ? PASS_EVENT_LOOK_GOOD : PASS_EVENT_LOOK_BAD);
    if (single_pass_machine_may_resume(&run.step))
        single_pass_run_tell(single_pass_door_configuration_lock() ? PASS_EVENT_LOCKED : PASS_EVENT_LOOK_BAD);
}

/* The work of one state of core 1. @return 0: this state is none of core 1's */
static int single_pass_run_state_advance(void)
{
    switch (run.step.state) {
    case PASS_STATE_LOOK:
        single_pass_run_begin_check();
        return 1;
    case PASS_STATE_EMPTY:
        single_pass_run_empty();
        return 1;
    case PASS_STATE_LOOK_AGAIN:
        single_pass_run_look_again();
        return 1;
    case PASS_STATE_SET:
        single_pass_run_set();
        return 1;
    case PASS_STATE_RUN:
        single_pass_run_await_ends();
        return 1;
    case PASS_STATE_STOP:
        single_pass_run_stop();
        return 1;
    case PASS_STATE_CLOSE:
        single_pass_run_close();
        return 1;
    case PASS_STATE_PROVE:
        single_pass_run_prove();
        return 1;
    case PASS_STATE_UNLOCK:
        single_pass_run_unlock();
        return 1;
    default:
        return 0;
    }
}

/* The begin of a visit: a receiver that goes in on the other core stops the camera, so the task asks where it runs before it touches anything. On the
 * wrong core this visit is a no, and a part that is held gets no look; the next visit asks again. @return 1: it runs where it must */
static int single_pass_run_is_on_its_core(void)
{
    if (single_pass_door_core_find() == run.known.core)
        return 1;
    single_pass_run_refuse(PASS_WHY_OTHER_CORE, run.step.state == PASS_STATE_HELD ? PASS_EVENT_LOOK_BAD : PASS_EVENT_NO);
    return 0;
}

/* One visit of core 1: all states that are its own, one after the other */
static void single_pass_run_visit(void)
{
    if (!single_pass_run_is_on_its_core())
        return;
    if (run.step.state == PASS_STATE_HELD)
        single_pass_run_held_check();
    while (single_pass_run_state_advance())
        ;
    single_pass_run_semaphore_return();              /* HELD: Canon needs it, and it protects nothing of ours */
}

/* Goes to core 1 for one visit, and back. A task that could not go there changes nothing: the visit itself asks where it runs */
static void single_pass_run_core_1_visit(void)
{
    single_pass_door_core_go(run.known.core);
    single_pass_run_visit();
    single_pass_door_core_go(HOME_CORE);
}

/* --- Core 0 --- */

/* AREA: asks for the memory and waits a short time for it */
static void single_pass_run_area(void)
{
    run.asked_at = single_pass_door_time_read();
    if (!single_pass_area_ask(&run.area)) {
        single_pass_run_refuse(PASS_WHY_AREA, PASS_EVENT_NO);
        return;
    }
    /* An answer that comes after the limit is still Canon's to give and ours to return: the machine goes on owing it (GRANT_OWED) */
    while (!single_pass_area_grant_receive(&run.area)) {
        if (single_pass_run_elapsed(run.asked_at) >= AREA_LIMIT_US) {
            single_pass_run_refuse(PASS_WHY_AREA, PASS_EVENT_LIMIT);
            return;
        }
        single_pass_door_sleep(1u);
    }
    single_pass_run_tell(PASS_EVENT_GRANTED);
}

/* Has the copy engine still its rights? A client without them stops the camera. Canon takes them with the live view, and its words change at least 10 ms
 * before. This look says so before anything is done; the door asks for the same words again before each single copy, for a copy that has failed is
 * repeated after a pause of 10 ms. @return 0: the machine has been told */
static int single_pass_run_may_copy(enum pass_event no)
{
    enum pass_state state = run.step.state;
    single_pass_run_memory_look_read(&run.now);
    if (run.step.state != state)
        return 0;                         /* the camera switches off */
    if (single_pass_look_may_copy(&run.now))
        return 1;
    single_pass_run_refuse(PASS_WHY_MEMORY, no);
    return 0;
}

/* PICTURE: borders, copies of the picture and the plan. The wait for the memory was long enough for another mode */
static void single_pass_run_picture(void)
{
    if (!single_pass_run_may_copy(PASS_EVENT_NO))
        return;
    enum pass_refused why = single_pass_area_fill(&run.area, &run.order.count, run.order.buffer, &run.units.words, &run.picture);
    if (why == PASS_REFUSED_NOT)
        single_pass_run_tell(PASS_EVENT_DONE);
    else
        run.step = single_pass_machine_picture_refuse(run.step, why);
}

/* Borders, map and the lines that are wanted, in this order. @return 1: everything was read, and the borders are whole */
static int single_pass_run_results_read(void)
{
    const struct single_pass_order *order = &run.order;
    const struct pass_taker map = {order->buffer, order->buffer_bytes, order->take, order->context};
    const struct pass_taker lines = {order->buffer, order->buffer_bytes, order->take_lines, order->context};
    return single_pass_area_borders_compare(&run.area, order->buffer, &run.spoiled) &&
           single_pass_area_map_read(&run.area, &map, &run.spoiled) &&
           single_pass_area_lines_read(&run.area, &order->lines, &lines, &run.spoiled);
}

/* MAP: the borders are whole, and all of the map has come */
static void single_pass_run_map(void)
{
    if (!single_pass_run_may_copy(PASS_EVENT_LIMIT))
        return;
    if (single_pass_run_results_read()) {
        single_pass_run_tell(PASS_EVENT_DONE);
        return;
    }
    run.checked = 0u;
    single_pass_run_tell(run.spoiled.how == PASS_SPOIL_PAINTED ? PASS_EVENT_NO : PASS_EVENT_LIMIT);
}

/* MEMORY: has the writer put down its whole map? On core 0, as all copies. No unit is touched. Only after a look that the copy engine has its rights,
 * for this may be long after the count. Without them nobody waits for better times: the memory is borrowed, and Canon may need it */
static void single_pass_run_memory(void)
{
    single_pass_run_memory_look_read(&run.now);
    int is_all = single_pass_look_may_copy(&run.now) && single_pass_area_is_map_written(&run.area, run_row);
    run.written = is_all ? PASS_WRITTEN_ALL : PASS_WRITTEN_NOT_ALL;
    single_pass_run_tell(PASS_EVENT_DONE);
}

/* One step of the proof by ones: fill, let some calls pass, look. Without the rights of the copy engine it begins anew. @return 1: all of them stand */
static int single_pass_run_proof_advance(void)
{
    /* calls 0: fill the place with ones. 1 to ONES_TICKS - 1: let some time pass. ONES_TICKS: look. Every way out without a success leaves 0: once more */
    uint32_t calls = run.ones;
    run.ones = 0u;
    if (!single_pass_look_may_copy(&run.now))
        return 0;
    if (calls >= ONES_TICKS)
        return single_pass_area_has_only_ones(&run.area, run_row);
    if (calls || single_pass_area_map_clear(&run.area, run_row).step == PASS_FETCH_GOOD)
        run.ones = calls + 1u;
    return 0;
}

/* ONES, one step for each call: everything is closed, but the writer was reset without an answer, and that is no proof that it has stopped. So the place
 * of the map is filled with ones, and some ticks later all of them must still stand; else once more, without an end. Whoever waits for the area gets it
 * at once: the clock of the writer is off, and a waiting caller of Canon's stops the camera after 5 s. While the camera switches off nothing is done,
 * and without the rights of the copy engine the proof begins anew when they are back */
static void single_pass_run_ones(void)
{
    single_pass_run_power_off_note((uint32_t)single_pass_door_is_power_off());
    if (run.step.power_off)
        return;
    single_pass_run_memory_look_read(&run.now);
    if (run.now.memory.waiting || single_pass_run_proof_advance())
        single_pass_run_tell(PASS_EVENT_DONE);
}

/* The work of one state: here, or in one visit of core 1 */
static void single_pass_run_step_do(void)
{
    switch (run.step.state) {
    case PASS_STATE_AREA:
        single_pass_run_area();
        break;
    case PASS_STATE_PICTURE:
        single_pass_run_picture();
        break;
    case PASS_STATE_MEMORY:
        single_pass_run_memory();
        break;
    case PASS_STATE_ONES:
        single_pass_run_ones();
        break;
    case PASS_STATE_MAP:
        single_pass_run_map();
        break;
    case PASS_STATE_RETURN:
        single_pass_area_return(&run.area);
        single_pass_run_tell(PASS_EVENT_DONE);
        break;
    default:
        single_pass_run_core_1_visit();
    }
}

/* Goes on until the count stands still. What is held, or owes its proof, gets one step first */
static void single_pass_run_drive(void)
{
    uint32_t due = run.step.state == PASS_STATE_HELD || run.step.state == PASS_STATE_ONES;
    while (due || !single_pass_machine_is_waiting(&run.step)) {
        due = 0u;
        single_pass_run_step_do();
    }
}

/* One look of the check. The words in memory first, here: only when they say that live view runs and that nobody needs a part does our user of the power go
 * in, else the check itself would switch units on behind a closed live view. Then the registers, on core 1, where Canon switches the clocks of single units.
 * @return PASS_FREE: "look" has everything. In every case our user is out again */
static enum pass_why single_pass_run_check_look(struct pass_look *look, struct pass_misfit *misfit)
{
    single_pass_run_memory_look_read(look);
    enum pass_why why = single_pass_look_why_memory_refused(look, &run.known, misfit);
    if (why)
        return why;
    single_pass_door_core_go(run.known.core);
    if (single_pass_door_core_find() != run.known.core) {
        why = PASS_WHY_OTHER_CORE;
    } else if (!single_pass_door_power_user_set(1)) {
        why = PASS_WHY_UNPOWERED;
    } else {
        single_pass_run_look_read(look);
        (void)single_pass_door_power_user_set(0);
    }
    single_pass_door_core_go(HOME_CORE);
    return why;
}

enum pass_why single_pass_check(struct pass_misfit *misfit)
{
    *misfit = (struct pass_misfit){0};
    if (run.step.state != PASS_STATE_REST)
        return PASS_WHY_NOT_CLOSED;       /* from here on no count is open, so the looks in "run" are free: they are too large for the stack */
    uint32_t age = single_pass_run_elapsed(run.looked_at);
    if (!run.looked || age > LOOKS_TOGETHER_US) {
        run.looked = 0u;
        single_pass_door_known_read(&run.known);
        enum pass_why no = single_pass_run_check_look(&run.now, misfit);
        if (no) {
            run.checked = 0u;             /* the "yes" of an earlier check is over too */
            return no;
        }
        run.looked = 1u;
        run.looked_at = single_pass_door_time_read();
        return PASS_WHY_NOT_CHECKED;
    }
    if (age < LOOKS_APART_US)
        return PASS_WHY_NOT_CHECKED;
    run.looked = 0u;
    enum pass_why why = single_pass_run_check_look(&run.before, misfit);                  /* what a count compares with */
    why = why ? why : single_pass_look_why_not_free(&run.before, &run.now, &run.known, misfit);
    if (why == PASS_WHY_OWN_TRACE)
        run.known.counted = 0u;
    run.checked = !why;
    return why;
}

/* Are the wanted lines in the picture, and does somebody take them? */
static int single_pass_run_has_lines(const struct single_pass_order *order)
{
    if (!order->lines.number)
        return 1;
    return order->take_lines && (uint32_t)order->lines.first + order->lines.number <= order->count.lines;
}

/* Is there a buffer that the copy engine can fill, and does somebody take the map out of it? */
static int single_pass_run_has_taker(const struct single_pass_order *order)
{
    return order->take && order->buffer && !((uintptr_t)order->buffer % BUFFER_STEP) && !(order->buffer_bytes % BUFFER_STEP) &&
           order->buffer_bytes >= PASS_BORDER_BYTES;
}

/* Can this order be carried out at all? The places are only an example, the numbers do not depend on them. They go where the plan of the count comes
 * later: too large for the stack. @pre no count is open */
static int single_pass_run_is_possible(const struct single_pass_order *order)
{
    return single_pass_plan_fill(&order->count, 0u, 0u, &run.units.words) && single_pass_run_has_taker(order) &&
           single_pass_run_has_lines(order);
}

/* Why no count can begin now */
static enum pass_why single_pass_run_why_not_begin(const struct single_pass_order *order)
{
    if (run.step.state != PASS_STATE_REST)
        return PASS_WHY_NOT_CLOSED;
    if (!single_pass_run_is_possible(order))
        return PASS_WHY_ORDER;
    if (run.step.power_off)
        return PASS_WHY_POWER_OFF;
    if (!run.checked)
        return PASS_WHY_NOT_CHECKED;
    return single_pass_door_wake_make() ? PASS_FREE : PASS_WHY_NO_WAKE;
}

/* The answer to this order */
static void single_pass_run_answer_write(struct single_pass_answer *answer)
{
    *answer = (struct single_pass_answer){.result = run.step.result, .refused = run.step.refused, .why = run.why, .misfit = run.misfit,
                                                   .spoiled = run.spoiled, .picture = run.picture, .open = run.step.open, .held_us = run.held_us};
}

/* The others may know when the counter is not used any more. @return 1: nothing at all is open */
static int single_pass_run_rest_note(void)
{
    if (single_pass_run_is_waveform_free()) {
        BARRIER();                       /* everything is back before the word says so */
        run_open = 0u;
    }
    return run.step.state == PASS_STATE_REST;
}

void single_pass_once(const struct single_pass_order *order, struct single_pass_answer *answer)
{
    single_pass_words_clear(answer, sizeof *answer);
    enum pass_why why = single_pass_run_why_not_begin(order);
    if (why) {
        answer->result = run.step.state == PASS_STATE_HELD || run.step.state == PASS_STATE_ONES ? PASS_RESULT_STUCK : PASS_RESULT_REFUSED;
        answer->refused = PASS_REFUSED_NOT_FREE;
        answer->why = why;
        answer->open = run.step.open;
        return;
    }
    run_open = 1u;
    BARRIER();                           /* busy before the first touch, for whoever asks single_pass_may_replace_receiver() */
    /* Everything of the count before is taken back, but not the state of the machine, the last looks, what is known of the camera and the ends of an
     * emptying: these go from count to count */
    single_pass_words_copy(&run.order, order, sizeof run.order);
    single_pass_words_clear(&run.units, sizeof run.units);
    run.ones = 0u;
    run.why = PASS_FREE;
    run.written = PASS_WRITTEN_UNKNOWN;
    run.misfit = (struct pass_misfit){0};
    single_pass_words_clear(&run.spoiled, sizeof run.spoiled);
    single_pass_words_clear(&run.picture, sizeof run.picture);
    run.held_us = 0u;
    single_pass_run_extra_ends_note();
    single_pass_run_tell(PASS_EVENT_ORDER);
    single_pass_run_drive();
    single_pass_run_answer_write(answer);
    single_pass_run_rest_note();
}

/* Canon has not answered for a long time. When nobody waits for the memory and nobody has it, our question is not there any more either, and a new one may
 * be asked. While it still stands in Canon's list the answer is owed */
static void single_pass_run_lost_answer_note(void)
{
    if (run.step.state != PASS_STATE_GRANT_OWED || single_pass_run_elapsed(run.asked_at) < ANSWER_LOST_US)
        return;
    single_pass_run_memory_look_read(&run.now);
    if (!run.now.memory.waiting && !run.now.memory.regions_in_use)
        single_pass_run_tell(PASS_EVENT_ANSWER_LOST);
}

int single_pass_all_is_closed(void)
{
    if (single_pass_area_grant_receive(&run.area))   /* Canon's late answer about the memory: it goes back at once */
        single_pass_run_tell(PASS_EVENT_GRANTED);
    single_pass_run_lost_answer_note();
    single_pass_run_drive();
    return single_pass_run_rest_note();
}

void single_pass_longest_read(struct single_pass_longest *longest)
{
    longest->last_look_us = single_pass_door_longest_read(PASS_PIECE_LAST_LOOK);
    longest->receivers_out_us = single_pass_door_longest_read(PASS_PIECE_RECEIVERS_OUT);
    longest->look_before_us = single_pass_door_longest_read(PASS_PIECE_LOOK_BEFORE);
    longest->look_read_us = single_pass_door_longest_read(PASS_PIECE_LOOK_READ);
    longest->look_start_us = single_pass_door_longest_read(PASS_PIECE_LOOK_START);
    longest->writer_ask_us = single_pass_door_longest_read(PASS_PIECE_WRITER_ASK);
    longest->claim_us = single_pass_door_longest_read(PASS_PIECE_CLAIM);
}

uint32_t single_pass_open_parts(void)
{
    return run.step.open;
}

int single_pass_is_known(void)
{
    return single_pass_door_is_known();
}

int single_pass_may_replace_receiver(uint32_t receiver)
{
    return single_pass_door_is_own_receiver(receiver) && !run_open;
}

uint32_t single_pass_receiver_look(uint32_t address)
{
    const uint32_t receiver = single_pass_door_register_read(address);
    /* not through single_pass_may_replace_receiver(): this runs on the stack of Canon's display task, where a call more is too much */
    return single_pass_door_is_own_receiver(receiver) && !run_open ? COUNTER_RECEIVER_CANONS : receiver;
}
