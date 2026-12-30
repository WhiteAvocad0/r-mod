/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_units.h: puts the numbers of a plan into the hardware and closes it again: cutter, scaler, counter, writer, the port and the reader.
 *
 * It decides nothing: which step comes when says single_pass_machine.h, the course stands in single_pass_run.c. Everything here runs on the worker while it is on core 1, and while the
 * semaphore is ours. Parts are bits of enum pass_open. Every step of the close may be done twice.
 *
 * "Ours": in every part that we have opened stands what we wrote last. When this is no longer so, somebody else has taken the part, and nothing may be
 * written into any part any more. */
#ifndef SINGLE_PASS_UNITS_H
#define SINGLE_PASS_UNITS_H
#include <stdint.h>
#include "single_pass_look.h"
#include "single_pass_machine.h"
#include "single_pass_plan.h"
#include "single_pass_door.h"

#define PASS_UNITS_COUNT 4u               /* in the order of the picture: cutter, scaler, counter, writer */

/* What we have written last, and what is awaited. All 0 before a count */
struct pass_units {
    struct pass_words words;
    uint32_t clocks;                      /* parts whose clock we have switched on */
    uint32_t sources[PASS_UNITS_COUNT], selector;                             /* what must stand there now */
    uint32_t numbers;                     /* 1: the numbers of the plan are in */
    uint32_t receivers;                   /* bits by enum pass_receiver: what we have put in */
    uint32_t started, cut;                /* cut: we have taken the supply away to stop a count */
    uint32_t asked, finished;             /* parts, only reader and writer. asked: to stop. finished: they have done all their work, so they owe no answer */
    enum pass_question question;          /* to the writer: what became of it */
    uint32_t answer_us;                   /* PASS_QUESTION_ANSWERED: so long after the question */
    uint32_t request;                     /* 1: it has answered, and Canon's handler has not served that yet: the request to stop still stands */
    uint32_t reader_waits;                /* 1: the reader has read all, and Canon's handler had not served its end within the limit */
    uint32_t events;                      /* of the writer: what waited for Canon's handler in the last look at a held count */
    uint32_t counts[PASS_RECEIVERS];      /* how often each receiver had been called before the question */
};

/** @brief Opens one part, still without a source: clock, no outside trigger, reset, ready to run with the data. @param part exactly one of
 *  PASS_OPEN_UNITS. Whether it is free is asked once more in one piece with the first writes; the reader has only the look before. @pre our power is in; the
 *  caller notes the part as open in the machine when the answer is 1. @return 0: somebody has it, nothing was written */
int single_pass_units_part_open(struct pass_units *units, uint32_t part);

/** @brief Puts our receiver at the counter in, or looks that it is still there. From now on it belongs to what must be ours, until the close is through.
 *  @param first as in single_pass_door.h. @return 0: the place holds another one */
int single_pass_units_counter_receiver_enter(struct pass_units *units, int first);
/** @brief It is gone, and the close goes on without it. @pre single_pass_look_is_counter_harmless() */
void single_pass_units_counter_receiver_forget(struct pass_units *units);

/** @brief Prepares the counter for emptying its memory: an old end is acknowledged. @pre the counter is open, its receiver is in */
void single_pass_units_empty_prepare(void);
/** @brief The emptying begins; its end calls PASS_RECEIVER_COUNTER_EMPTY */
void single_pass_units_empty_start(void);
/** @brief @pre the end came. The counter may take pixels now */
void single_pass_units_empty_finish(void);

/** @brief Writes all numbers of the plan. @pre no part has a source */
void single_pass_units_numbers_write(struct pass_units *units);
/** @brief Do the numbers stand that would send the writer to a wrong place? @return 1 or 0 */
int single_pass_units_numbers_compare(const struct pass_units *units);

/** @brief Links the parts, puts the receivers of both ends in and throws away what came in meanwhile. Only the start is missing then.
 *  @return 0: a part had a source already, the rest was left out */
int single_pass_units_link(struct pass_units *units);
/** @brief Has a receiver been called since it was noted? @return 1 or 0 */
int single_pass_units_has_come(const struct pass_units *units, enum pass_receiver which);

/** @brief Has the reader read its whole picture, although nobody told us? Its own word of how far it has read says so. That happens when somebody else's
 *  receiver stood in our place just at the end, or when the interrupt is still on its way. The word is 0 after the preparing of the channel, so it
 *  cannot come from an older count. Never enough for a good count, for that both ends have to be told. Judges a look, touches nothing. @return 1 or 0 */
int single_pass_units_has_untold_end(const struct pass_units *units, const struct pass_look *look, uint32_t open);
/** @brief Waits up to 1 ms until that end is told, once in a count. Touches no hardware. The interrupts stay on, so somebody else may take a part
 *  meanwhile: only a new look says what may be done after it */
void single_pass_units_reader_end_await(const struct pass_units *units);
/** @brief The reader counts as finished, told or not, when no end waits for Canon's handler any more. One that still waits is noted: that reader is not
 *  asked, and only it is held, for it has read all. @pre look: a new one after the wait, the way is ours */
void single_pass_units_untold_end_note(struct pass_units *units, const struct pass_look *look);

/** @brief Nothing new comes in any more (written once), so that reader and writer can be asked to stop. A part whose own end has come has finished as in a good count:
 *  nobody knows whether it would answer, and a reader that does not could never be proven closed. @pre the way was ours in a look directly before
 *  @return 0: both have finished, nothing is written and nobody has to be asked */
int single_pass_units_supply_cut(struct pass_units *units, uint32_t open);
/** @brief May the writer have finished although it has told no end? So it is when the reader is done, so that a whole picture may have come through, and
 *  the writer has not been asked yet. A finished writer that is asked may never answer, so the borrowed memory has to be looked at first.
 *  @pre the supply is cut. @return 1 or 0 */
int single_pass_units_is_writer_silent(const struct pass_units *units, uint32_t open);
/** @brief The writer has put down its whole map, as the memory shows: it counts as finished and is not asked. @pre the way was ours in a look after that */
void single_pass_units_written_map_note(struct pass_units *units);
/** @brief Does an event of the writer wait for Canon's handler? Judges a look. @return 1 or 0, 0 also when the writer is not open */
int single_pass_units_has_writer_event(const struct pass_look *look, uint32_t open);
/** @brief The same for the looks at a held count, a tick apart: is there one that did not wait in the last look yet? Only such a one holds the close up. An
 *  older one had a whole tick to be served; the stop or the close ends it. @return 1 or 0 */
int single_pass_units_has_new_event(struct pass_units *units, const struct pass_look *look, uint32_t open);
/** @brief Before the question to the writer: gives an event that waits up to 1 ms to be served. The interrupts are on, so a new look has to follow */
void single_pass_units_old_events_await(void);
/** @brief Ends what still waits after that. Its receiver goes with it and is put in anew before the question. @pre the way was ours in that look */
void single_pass_units_old_events_end(struct pass_units *units);
/** @brief The writer has answered, and Canon's handler has not served that within the limit: ends the answer and takes the request back. The writer has
 *  finished then, and owes no proof. @pre the way was ours in a look directly before. @return 0: the writer is somebody else's now, nothing is written */
int single_pass_units_answer_end(struct pass_units *units);
/** @brief Asks reader and writer to stop, each once and only when it is open and still at work. The reader first: Canon's service for it needs the
 *  interrupts on. When this returns the answer of the writer stands there, or the request is taken back (units.question). A writer that did not answer
 *  may still write: some good looks before its close, and a proof before the area goes back.
 *  @pre the supply is cut, and the way was ours in a look after that; the interrupts are on. @return PASS_FREE. PASS_WHY_READER, PASS_WHY_WRITER: this one
 *  could not be asked now, a later call asks it once more */
enum pass_why single_pass_units_stop_ask(struct pass_units *units, uint32_t open);
/** @brief While a count is held after a stop: has the writer's own end come, although its answer has not? From now on it counts as finished. It came
 *  after the supply was cut, so it shall be some ticks old before the stop goes on. @return 1 once: let the good looks begin anew */
int single_pass_units_late_end_note(struct pass_units *units);
/** @brief Does a request to the writer still stand that it has answered? Then it must not be closed: Canon's handler takes the request out, or after the
 *  limit single_pass_units_answer_end().
 *  @return 1 or 0, 0 also when the writer is not open */
int single_pass_units_has_request(const struct pass_units *units, uint32_t open);
/** @brief Have those that are open answered, or finished? A part that Canon has closed owes no answer. That of the writer counts only when our receiver
 *  was called and the request is out of the unit; a writer whose request was taken back owes none. @return 1 or 0 */
int single_pass_units_have_answered(struct pass_units *units, uint32_t open);

/** @brief Which of our receivers must not stand anywhere any more after the close: that of the reader's end, and that of its stop when this count has
 *  asked for one and the reader is still ours. One that Canon has cut off before the answer stays there for ever and harms nobody.
 *  @return bits by enum pass_receiver */
uint32_t single_pass_units_receivers_gone_find(const struct pass_units *units, uint32_t open);

/** @brief Closes the parts that are open. @param open without PASS_OPEN_READER the reader stays open and keeps its receivers, for one that never answers.
 *  @pre those that are closed of reader and writer have finished, have answered or owe nothing, or nothing was started
 *  @return 0: a receiver has to stay in, because an event waits for it or the interrupt is not ours; call it again later */
int single_pass_units_close(struct pass_units *units, uint32_t open);

/** @brief Does what we wrote last still stand in the open parts? Judges a look, touches nothing. @return 1 or 0. 0 also when registers could not be read */
int single_pass_units_are_ours(const struct pass_units *units, const struct pass_look *look, uint32_t open);
/** @brief The same question once a count is held: may the stop and the close go on? Then a unit is also ours when somebody has taken its source away but
 *  has left its clock on, as long as our words stand in it: else nobody would ever switch the clock off. A writer that has not finished has to be asked
 *  to stop first, so its receiver must still be there. Never good enough for a start, for a link is missing. @return 1 or 0 */
int single_pass_units_may_close(const struct pass_units *units, const struct pass_look *look, uint32_t open);
/** @brief Which of the open parts are proven closed: Canon has switched them off, or our own close is confirmed. A unit is closed only without a source and
 *  without a clock. Judges a look, touches nothing. A receiver of ours that went with such a part is expected no more. @return bits of enum pass_open */
uint32_t single_pass_units_closed_find(struct pass_units *units, const struct pass_look *look, uint32_t open);
#endif
