/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_door.h: the only door from this module to the camera. Every register, every service of Canon's, the clock and the interrupts are reached through
 * these functions and nowhere else. In an image single_pass_door_driver.c stands behind the door, in the tests an invented unit that knows the rules.
 *
 * Every function that can fail returns 1 when it did what it says and 0 when not. The three copies say which step said no, and what it answered.
 *
 * Words: a "receiver" is a function of ours that runs in the interrupt when a part has finished; it only counts and notes the time. An "answer" is what
 * reader and writer send when they were asked to stop. "Window": the upper half of an address of 64 bits, 1 for Canon's pictures, 3 for our area.
 *
 * One task calls all of them. Area, copies and the picture on core 0; everything from the look of a count to the return of the power on core 1, where the
 * task goes with single_pass_door_core_go(). single_pass_door_memory_look_read(), single_pass_door_is_power_off() and single_pass_door_receiver_count()
 * are for both. Nobody outside of these files calls these functions. */
#ifndef SINGLE_PASS_DOOR_H
#define SINGLE_PASS_DOOR_H
#include <stdint.h>
#include "single_pass_look.h"
#include "single_pass_plan.h"

/* Canon's newest picture that is surely whole */
struct pass_picture {
    uint64_t address;
    uint32_t frame;                       /* its number: the same before and after a copy means that the copy is whole */
    uint32_t lines;
};

/* What Canon has granted. question: the number of ours that it answers, so that a late grant is known */
struct pass_grant {
    uint64_t address;
    uint32_t bytes, handle, question;
};

enum pass_receiver {
    PASS_RECEIVER_WRITER_END,
    PASS_RECEIVER_WRITER_ANSWER,
    PASS_RECEIVER_READER_END,
    PASS_RECEIVER_READER_ANSWER,          /* goes in with the question, single_pass_door_reader_stop() */
    PASS_RECEIVER_COUNTER_EMPTY,          /* goes in with single_pass_door_counter_receiver_enter() */
    PASS_RECEIVERS
};

/* Work whose time is measured. All but PASS_PIECE_LOOK_BEFORE is done with the interrupts of core 1 off, so it has to be short */
enum pass_piece {
    PASS_PIECE_LAST_LOOK,                 /* last look and start, from interrupts off to interrupts on */
    PASS_PIECE_RECEIVERS_OUT,             /* last look at the events of the writer, its receivers out */
    PASS_PIECE_LOOK_BEFORE,               /* the same look just before with the interrupts on, reading only. Interrupts that come in between are in its time */
    PASS_PIECE_LOOK_READ,                 /* part of PASS_PIECE_LAST_LOOK: reading the words */
    PASS_PIECE_LOOK_START,                /* the rest of it: comparing them, the question whether the order still stands, and the start */
    PASS_PIECE_WRITER_ASK,                /* the question to the writer: last look, the wait for the answer, and taking back what was not answered */
    PASS_PIECE_CLAIM,                     /* is a unit free, and our first writes to it: single_pass_door_claim_begin() */
    PASS_PIECES
};

/** @brief Is this what our receiver at the counter looks like, as Canon keeps it? Any task, any core, reads nothing of the camera. @return 1 or 0 */
int single_pass_door_is_own_receiver(uint32_t receiver);

/** @brief Are Canon's numbers for a count known on this firmware? Any task, any core, reads nothing of the camera. @return 0: no other function here may be called */
int single_pass_door_is_known(void);

/** @brief A register of the units or of the port. @pre our own power is in: a register without a clock stops the processor */
uint32_t single_pass_door_register_read(uint32_t address);
/** @brief The same for writing. What was written to memory before is there before the register gets its value */
void single_pass_door_register_write(uint32_t address, uint32_t value);

/** @brief Reads everything that single_pass_look.h judges, at one moment: memory first, and registers only when
 *  single_pass_look_may_read_registers() allows it. Reads only, changes nothing. @pre on core 1, our own user of the power is in: without it the
 *  registers are left out ("taken" 0), for Canon could take the power away while one of them is read, and that stops the camera */
void single_pass_door_look_read(struct pass_look *look);

/** @brief The same without a register: "taken" is 0 and the registers are 0. Any core, any time, also while the units have no power */
void single_pass_door_memory_look_read(struct pass_look *look);

/** @brief Does the camera switch off? Reads one word of memory, no register. @return 1 or 0 */
int single_pass_door_is_power_off(void);

/** @brief What the door knows of itself: the core that the hardware wants, and what our receiver at the counter looks like. The rest is untouched */
void single_pass_door_known_read(struct pass_known *known);

/** @brief Finds Canon's newest whole picture. @return 0: there is none now */
int single_pass_door_picture_find(struct pass_picture *picture);

/** @brief Asks Canon for the area; the answer comes later. @param question comes back with the grant. @return 0: Canon has not taken the question */
int single_pass_door_area_ask(uint32_t question);
/** @brief Has a grant come, also a late one? @return 1 once for each grant */
int single_pass_door_area_grant_receive(struct pass_grant *grant);
/** @brief Gives the area back. @pre no part of the hardware is open any more: after this the memory is Canon's */
void single_pass_door_area_return(const struct pass_grant *grant);
/* Which step of a copy said no. The numbers stay as they are, log rows hold them */
enum pass_fetch_step {
    PASS_FETCH_GOOD = 0,
    PASS_FETCH_MARKS_BEGIN = 1,           /* Canon's begin, when what stands in the buffer goes to the memory: all of a write, the first half of a read */
    PASS_FETCH_MARKS_END = 2,             /* its end */
    PASS_FETCH_BUFFER_BEGIN = 3,          /* Canon's begin, when the buffer is made ready for the engine to write */
    PASS_FETCH_WINDOW = 4,                /* an address in none of the engine's windows, the engine was not asked. answer: the upper half of it */
    PASS_FETCH_COPY = 5,                  /* the engine. answer: below 0 */
    PASS_FETCH_BUFFER_END = 6,            /* Canon's end: whether the processor sees the new bytes is not known */
    PASS_FETCH_MISSED = 7,                /* all said "done", but an old word still stands there (single_pass_fetch.h). answer: its place in the piece, bytes */
    PASS_FETCH_RIGHT = 8                  /* the engine has no right to the memory any more: Canon has closed the live view, or closes it now. It was not asked */
};
struct pass_fetched {
    enum pass_fetch_step step;
    int32_t answer;                       /* what this step itself said, 0 when all was good */
};

/** @brief Copies from memory to memory in one piece and waits for the end. Directly before the order Canon's words are asked whether the engine still has its
 *  rights, for without them the engine stops the camera; that holds for each copy of the two functions below too. @pre target and bytes are multiples of 32, the source is one of 16: Canon's
 *  live picture stands at such places, and the engine takes it exactly from there. @return PASS_FETCH_GOOD: the engine has finished; whether the processor
 *  sees the new bytes shows only their content (single_pass_fetch.h). Else PASS_FETCH_WINDOW, _RIGHT or _COPY, and nothing was copied */
struct pass_fetched single_pass_door_memory_copy(uint64_t target, uint64_t source, uint32_t bytes);
/** @brief From a buffer of the CPU into the area and waits for the end, the cache is taken care of. @pre buffer, target and bytes are multiples of 32: a
 *  buffer of the CPU has whole lines of the cache. @return the first step that said no, or PASS_FETCH_GOOD */
struct pass_fetched single_pass_door_memory_write(uint64_t target, const void *buffer, uint32_t bytes);
/** @brief The way back, out of the area into a buffer of the CPU. What stands in the buffer goes to the memory before the copy: so it is still there when
 *  the copy has not arrived. @pre as before, and nobody else touches the buffer meanwhile. @return the first step that said no, or PASS_FETCH_GOOD */
struct pass_fetched single_pass_door_memory_read(void *buffer, uint64_t source, uint32_t bytes);

/** @brief Takes Canon's semaphore of the memory configuration, waits at most one tick. Canon's live view waits for it too, so hold it for some ms only.
 *  After a return that reported a fault it is the same one that is taken anew, whatever Canon's word names by then. @return 1: it is ours */
int single_pass_door_configuration_lock(void);
/** @brief Gives back the one that was taken, also when Canon's word names another one by now. @return 0: Canon reports a fault, nobody knows who has it. Never call it a second time then */
int single_pass_door_configuration_unlock(void);
/** @brief Our own entry as a user of the units, so that they keep their power whatever Canon does. Every read and every write of a register stands between in
 *  and out. @param add 1: in, 0: out. @pre from a task with the interrupts on, for both wait for a lock of Canon's. In: live view is open, else this
 *  would switch units on. Out: once for each time in, after the last register and after the semaphore went back
 *  @return 1: done. 0: a unit has no user at all after it. Then ours is out again everywhere, and there is nothing to take out */
int single_pass_door_power_user_set(int add);

/** @brief From here to the end no task and no handler of Canon's runs on this core: for the question whether a unit is free and the first writes to it. Canon
 *  opens these units on core 1 too, so nobody can come in between. As short as possible, no waiting inside. @return what the end needs */
uint32_t single_pass_door_claim_begin(void);
void single_pass_door_claim_end(uint32_t before);

/** @brief Makes the reader ready for this picture, still standing. @pre the semaphore is ours */
void single_pass_door_reader_open(const struct pass_words *words);
/** @brief Throws away what the reader has taken in. Needed once more after the links are made */
void single_pass_door_reader_reset(void);
/* What became of a start */
enum pass_start {
    PASS_START_DONE,
    PASS_START_MOVED,                     /* a word is not as it was: nothing was started */
    PASS_START_STOP_WANTED                  /* all words are good, but nobody wants this count any more: nothing was started */
};
/** @brief The start of the whole count. First a whole look with the interrupts on. Then interrupts of this core off, the last look, the start: one piece,
 *  so Canon has only some us to come between. The first look finds what has moved already, and brings words and code into the cache for the second. The
 *  second reads everything again but the table of partners: Canon fills that once at its start, so its number is taken from the first.
 *  @param wanted the look that was good before this visit
 *  @param is_stop_wanted asked once, directly before the start and with the interrupts off, for the other core can take its order back during both looks.
 *  It has to be short: some words of memory. @return 1: do not start */
enum pass_start single_pass_door_start_if_still_good(const struct pass_look *wanted, int (*is_stop_wanted)(void));
/** @brief The longest time of this piece since the camera was switched on, in us. Any task. @return 0: it has not run yet */
uint32_t single_pass_door_longest_read(enum pass_piece which);
/** @brief Canon's own work after the end of the reader. @pre its end came */
void single_pass_door_reader_end_finish(void);
/** @brief Asks the reader to stop. @return 0: its partner word is not the right one, it was not asked, for Canon would stop the camera */
int single_pass_door_reader_stop(void);
/** @brief Closes the reader and gives it back to Canon's driver */
void single_pass_door_reader_close(void);

/** @brief Puts a receiver in. @param which PASS_RECEIVER_WRITER_END, PASS_RECEIVER_WRITER_ANSWER or PASS_RECEIVER_READER_END. @pre called from a task */
void single_pass_door_receiver_enter(enum pass_receiver which);
/** @brief Both receivers of the writer out, also one that was not in. An event that comes without its receiver stops the camera, so look and removal are
 *  one piece with the interrupts of this core off. @pre on core 1. @return 0: an event waits, both are still in: ask again, the
 *  event is served meanwhile */
int single_pass_door_writer_receivers_remove(void);
/* What became of the question to the writer */
enum pass_question {
    PASS_QUESTION_NOT_ASKED,              /* the writer is not as we left it, an event of it waits, or the camera switches off: nothing was written */
    PASS_QUESTION_ANSWERED,               /* its answer stands in its word. Canon's handler serves it as soon as the interrupts are on, and takes the
                                           * request back: until then the request stands, see single_pass_door_is_request_over() */
    PASS_QUESTION_TAKEN_BACK              /* no answer in time. The request is gone, but nobody knows whether the writer has stopped */
};
/** @brief Asks the writer to stop, waits for the answer and takes the request back when none comes: one piece with the interrupts of this core off, at
 *  most 20 us. A request must never outlive the piece: Canon could open the writer with it, and an answer without a receiver stops the camera. Canon can
 *  open it only on this core, for its interrupt belongs here, so nothing comes in between.
 *  @param start where our map begins: with this number, a clock, no source and our two receivers the writer is ours
 *  @param answer_us from the question to the answer; written only with PASS_QUESTION_ANSWERED
 *  @pre on core 1, the semaphore is ours, the supply is cut, the receiver of the answer is in, and a whole look was good before */
enum pass_question single_pass_door_writer_ask(uint32_t start, uint32_t *answer_us);
/** @brief Ends events of the writer that Canon's handler has not served within the limit: on a healthy camera that does not happen, and waiting longer
 *  brings nothing. One piece with the interrupts of this core off: Canon's service empties the place of each such event, masks it and acknowledges it, and a
 *  request to stop that still stands is taken back. A handler that runs later finds no event and does nothing.
 *  @param start where our map begins: with another number, another source or a receiver of somebody else the writer is not ours, and nothing is written
 *  @param events bits: end these too, whether they wait or not. @pre on core 1, the semaphore is ours
 *  @return bits of the events that are ended, their receivers are out. 0: the writer is somebody else's, or no event waited */
uint32_t single_pass_door_writer_events_end(uint32_t start, uint32_t events);
/** @brief Has Canon's handler taken the request to the writer back? Clock and request are read in one piece with the interrupts of this core off, for
 *  without a clock the second one must not be read. @pre on core 1. @return 1: yes. 0: it stands, or the writer has no clock */
int single_pass_door_is_request_over(void);
/** @brief The receiver of the reader's end out. That of a stop goes by itself: Canon's handler empties its place right after the answer.
 *  @pre called from a task with the interrupts on. @return 0: its interrupt belongs to the other core alone, the receiver is still in */
int single_pass_door_reader_receiver_remove(void);
/** @brief The counter's receiver has a life of its own: it goes in once and stays.
 *  @param first 1: put it in through Canon's service, which empties the place first. 0: only look that it is still ours. @return 0: it is not ours */
int single_pass_door_counter_receiver_enter(int first);
/** @brief How often a receiver was called since the camera was switched on. Never set back: note it before the question and compare after it */
uint32_t single_pass_door_receiver_count(enum pass_receiver which);

/** @brief The semaphore that wakes our task at an end is there. The first call makes it. @return 0: Canon has refused it, the next call tries once more */
int single_pass_door_wake_make(void);
/** @brief The task that calls it goes on on this core. Whether it has worked says single_pass_door_core_find(). @pre the interrupts are on */
void single_pass_door_core_go(uint32_t core);
/** @brief Which core runs the caller, as the processor itself says it. @return 0 or 1 */
uint32_t single_pass_door_core_find(void);
/** @brief Core 1, while an end of reader or writer is awaited: sleeps until one comes, at most one tick. It may come back without one: the caller looks
 *  at single_pass_door_receiver_count() and at the time, and asks again */
void single_pass_door_receiver_wait(void);
/** @brief The calling task sleeps, at least about so long */
void single_pass_door_sleep(uint32_t ms);

/** @brief Time in us; it runs over after 71 minutes, so only compare differences */
uint32_t single_pass_door_time_read(void);
#endif
