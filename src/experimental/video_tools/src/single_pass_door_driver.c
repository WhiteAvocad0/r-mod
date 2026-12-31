/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Hardware driver. single_pass_door_driver.c: the door single_pass_door.h in a camera. The only one of these files that calls Canon's functions for the hardware.
 *
 * It holds what has to happen on the spot: the short pieces with the interrupts of core 1 off, the barriers between the two cores, and the receivers that
 * Canon calls. When to do what is decided behind the door, in single_pass_run.c. */
#include "single_pass_canon.h"
#include "single_pass_words.h"
#include "single_pass_door.h"
#include "single_pass_read.h"
#include "single_pass.h"

#define CORE 1u                           /* everything with the hardware runs there, and so do its interrupts */
#define TICK_MS 10u                       /* the shortest wait with a limit; 0 would wait for ever */
#define WINDOW 3u                         /* upper half of the address of our area */
#define FIRST_WINDOW 1u                   /* of those that the copy engine knows */
#define LAST_WINDOW 5u
#define PICTURE_FORMAT 5u                 /* 8-bit 4:2:2 */
#define COPY_CHANNEL 1u
#define COPY_MODE 2u
#define BUFFER_READ_BY_ENGINE 0u          /* direction of a buffer of the CPU. Begin: the cache is written back to the memory. End: nothing */
#define BUFFER_WRITTEN_BY_ENGINE 1u       /* begin: the cache is thrown out, not written back. End: thrown out once more, so the processor sees the memory */
#define BUFFER_MODE 1u                    /* as the description gives it, without saying what it means */
#define WRITER 0x0D000202u                /* Canon's numbers of the units */
#define COUNTER 0x0B000000u
#define COUNTER_EVENT 1u
#define WRITER_ASK_US 15u                 /* own choice, from interrupts off: seen on a camera are answers within 4 us, and taking back must fit below 20 */
#define WRITER_RESETS 15u                 /* so often 0 before the pulse, as Canon's handler does it when it serves the answer */
#define ANSWERS 4u                        /* power of 2. At most one question is open, so there is room for more answers than can come */

/* Answers of Canon about the area: its task writes, the caller's task reads */
static struct {
    struct { uint32_t handle, question; } answers[ANSWERS];
    volatile uint32_t written;
    uint32_t read;
} door_grants;
static volatile uint32_t door_ends[PASS_RECEIVERS];
static volatile uint32_t door_area, door_power;        /* 1: ours, in. For the looks of both cores */
static uint32_t door_semaphore;           /* handle of Canon's semaphore while it is ours, else 0 */
static uint32_t door_semaphore_lost;      /* the same after a return that reported a fault, until it is taken anew */
static volatile uint32_t door_longest[PASS_PIECES];                           /* us */
static uint32_t door_claimed_at;          /* when the interrupts went off for a claim */
static uint32_t door_wake;                /* Canon's semaphore that wakes our task, 0: not made yet */
static struct pass_look door_look;        /* too large for the stack. Only our task uses it, for the start and for each copy, one after the other */

/* Each receiver of ours, in the interrupt: counts, then wakes the task when it sleeps for this one. The semaphore is made before any receiver goes in */
static void single_pass_door_end_receive(uint32_t which)
{
    if (which < PASS_RECEIVERS)
        door_ends[which] = door_ends[which] + 1u;
    if (which == PASS_RECEIVER_WRITER_END || which == PASS_RECEIVER_READER_END)
        (void)single_pass_api.semaphore_give(door_wake);   /* already full: nothing changes */
}

/* How Canon keeps this function: its address with the lowest bit 1 */
static uint32_t single_pass_door_own_receiver_find(void)
{
    return (uint32_t)(uintptr_t)single_pass_door_end_receive | 1u;
}

int single_pass_door_is_own_receiver(uint32_t receiver)
{
    return receiver == single_pass_door_own_receiver_find();
}

int single_pass_door_is_known(void)
{
    return single_pass_api.numbers_known() != 0u;
}

uint32_t single_pass_door_register_read(uint32_t address)
{
    return WORD(address);
}

void single_pass_door_register_write(uint32_t address, uint32_t value)
{
    BARRIER();                           /* memory and earlier registers first, for the unit that reads both */
    single_pass_api.write(address, value);
}

/* What a look finds in the memory. @param partner_channels how many channels have our reader's partner, counted a moment ago; 0: count them in this look */
static void single_pass_door_words_fill(struct pass_look *look, uint32_t partner_channels)
{
    struct pass_own own = {.receiver = single_pass_door_own_receiver_find(), .power = door_power, .area = door_area,
                           .partner_channels = partner_channels};
    for (uint32_t which = 0; which < PASS_RECEIVERS; which++)
        own.ends += door_ends[which];
    single_pass_read_look_fill(look, &own);
}

/* One look with the registers. The interrupts are off for them: Canon switches the clock of a single unit on core 1, and it must not go between the question
 * for it and the reading. That the units have power at all is what our own user is for: without it no register is read */
static void single_pass_door_look_fill(struct pass_look *look, uint32_t partner_channels)
{
    single_pass_door_words_fill(look, partner_channels);
    const uint32_t before = single_pass_api.quiet();
    single_pass_read_registers_add(look);
    single_pass_api.loud(before);
}

void single_pass_door_look_read(struct pass_look *look)
{
    single_pass_door_look_fill(look, 0u);
}

void single_pass_door_memory_look_read(struct pass_look *look)
{
    single_pass_door_words_fill(look, 0u);
}

int single_pass_door_is_power_off(void)
{
    return WORD(POWER_OFF_STATE) != 0u;
}

void single_pass_door_known_read(struct pass_known *known)
{
    known->core = CORE;
    known->counter_receiver = single_pass_door_own_receiver_find();
    known->counter_argument = PASS_RECEIVER_COUNTER_EMPTY;
}

int single_pass_door_picture_find(struct pass_picture *picture)
{
    return single_pass_read_picture_find(picture);
}

/* Canon's answer, in its resource task */
static void single_pass_door_area_granted_receive(uint32_t question, uint32_t handle)
{
    uint32_t written = door_grants.written;
    door_area = 1u;                       /* before the answer: a look must not count our own memory as somebody else's */
    door_grants.answers[written % ANSWERS].handle = handle;
    door_grants.answers[written % ANSWERS].question = question;
    BARRIER();                           /* the answer before its number, for the caller's task on the other core */
    door_grants.written = written + 1u;
}

int single_pass_door_area_ask(uint32_t question)
{
    single_pass_api.area_ask(MEMORY_AREA, single_pass_door_area_granted_receive, question);
    return 1;
}

int single_pass_door_area_grant_receive(struct pass_grant *grant)
{
    if (door_grants.written == door_grants.read)
        return 0;
    BARRIER();                           /* the number before the answer that Canon's task has written before it */
    uint32_t place = door_grants.read % ANSWERS;
    grant->handle = door_grants.answers[place].handle;
    grant->question = door_grants.answers[place].question;
    grant->address = single_pass_api.area_address(grant->handle, 0u, 0u);
    grant->bytes = single_pass_api.area_size(grant->handle, 0u);
    door_grants.read++;
    return 1;
}

/* Canon tells that the area is back; nobody waits for it */
static void single_pass_door_area_returned_receive(uint32_t argument)
{
    (void)argument;
}

void single_pass_door_area_return(const struct pass_grant *grant)
{
    door_area = 0u;
    single_pass_api.area_return(grant->handle, single_pass_door_area_returned_receive, 0u);
}

/* Canon stops the camera when the upper half of an address of a copy is none of its windows */
static int single_pass_door_is_window(uint64_t address)
{
    uint32_t window = (uint32_t)(address >> 32);
    return window >= FIRST_WINDOW && window <= LAST_WINDOW;
}

/* One order to the copy engine. It knows only the memory, never what stands in the cache. All copies come through here, and each one asks for the rights
 * again: between two of them our task may have slept, and Canon may have closed the live view */
struct pass_fetched single_pass_door_memory_copy(uint64_t target, uint64_t source, uint32_t bytes)
{
    if (!single_pass_door_is_window(target))
        return (struct pass_fetched){PASS_FETCH_WINDOW, (int32_t)(target >> 32)};
    if (!single_pass_door_is_window(source))
        return (struct pass_fetched){PASS_FETCH_WINDOW, (int32_t)(source >> 32)};
    single_pass_read_rights_fill(&door_look);
    if (!single_pass_look_may_copy(&door_look))
        return (struct pass_fetched){PASS_FETCH_RIGHT, 0};
    int32_t said = single_pass_api.copy((uint32_t)target, (uint32_t)(target >> 32), (uint32_t)source, (uint32_t)(source >> 32), bytes, COPY_CHANNEL, COPY_MODE);
    return (struct pass_fetched){said ? PASS_FETCH_COPY : PASS_FETCH_GOOD, said};
}

/* Makes a buffer of the CPU ready for the engine. @param mapped its address for the engine. @return Canon's answer, 0: good */
static int32_t single_pass_door_buffer_begin(uint32_t address, uint32_t bytes, uint32_t direction, uint64_t *mapped)
{
    uint32_t bus[2] = {0u, 0u};           /* Canon writes the address for the engine here: lower half, then the window */
    int32_t said = single_pass_api.buffer_begin(bus, address, bytes, direction, BUFFER_MODE);
    *mapped = (uint64_t)bus[1] << 32 | bus[0];
    return said;
}

struct pass_fetched single_pass_door_memory_write(uint64_t target, const void *buffer, uint32_t bytes)
{
    uint32_t address = (uint32_t)(uintptr_t)buffer;
    uint64_t mapped;
    int32_t said = single_pass_door_buffer_begin(address, bytes, BUFFER_READ_BY_ENGINE, &mapped);
    if (said)
        return (struct pass_fetched){PASS_FETCH_MARKS_BEGIN, said};
    /* The end belongs to the begin, also after a copy that failed. The first fault is the one that is told */
    struct pass_fetched copied = single_pass_door_memory_copy(target, mapped, bytes);
    said = single_pass_api.buffer_end(address, bytes, BUFFER_READ_BY_ENGINE, BUFFER_MODE);
    if (copied.step == PASS_FETCH_GOOD && said)
        return (struct pass_fetched){PASS_FETCH_MARKS_END, said};
    return copied;
}

struct pass_fetched single_pass_door_memory_read(void *buffer, uint64_t source, uint32_t bytes)
{
    uint32_t address = (uint32_t)(uintptr_t)buffer;
    uint64_t mapped;
    /* The second begin throws away what the processor has put into the buffer, so that has to go to the memory first */
    int32_t said = single_pass_door_buffer_begin(address, bytes, BUFFER_READ_BY_ENGINE, &mapped);
    if (said)
        return (struct pass_fetched){PASS_FETCH_MARKS_BEGIN, said};
    said = single_pass_api.buffer_end(address, bytes, BUFFER_READ_BY_ENGINE, BUFFER_MODE);
    if (said)
        return (struct pass_fetched){PASS_FETCH_MARKS_END, said};
    said = single_pass_door_buffer_begin(address, bytes, BUFFER_WRITTEN_BY_ENGINE, &mapped);
    if (said)
        return (struct pass_fetched){PASS_FETCH_BUFFER_BEGIN, said};
    struct pass_fetched fetched = single_pass_door_memory_copy(mapped, source, bytes);
    said = single_pass_api.buffer_end(address, bytes, BUFFER_WRITTEN_BY_ENGINE, BUFFER_MODE);
    if (fetched.step == PASS_FETCH_GOOD && said)
        return (struct pass_fetched){PASS_FETCH_BUFFER_END, said};
    return fetched;
}

int single_pass_door_configuration_lock(void)
{
    /* One whose return went wrong is taken again, not the one of today: only a success on it says that Canon had it back. One tick at most, so a semaphore
     * that Canon keeps does not stop our task */
    uint32_t semaphore = door_semaphore_lost ? door_semaphore_lost : WORD(MEMORY_SEMAPHORE);
    if (!semaphore || single_pass_api.semaphore_take(semaphore, TICK_MS) != 0)
        return 0;
    door_semaphore_lost = 0u;
    door_semaphore = semaphore;
    return 1;
}

int single_pass_door_configuration_unlock(void)
{
    uint32_t semaphore = door_semaphore;                  /* the one that was taken: Canon's word may hold another one by now */
    door_semaphore = 0u;
    if (semaphore && single_pass_api.semaphore_give(semaphore) == 0)
        return 1;
    door_semaphore_lost = semaphore;
    return 0;
}

int single_pass_door_power_user_set(int add)
{
    static const uint8_t own[ENGINE_UNITS] = ENGINE_USERS_OWN;
    const uint32_t *units = (const uint32_t *)(uintptr_t)ENGINE_MOVIE_UNITS;
    if (!add) {
        door_power = 0u;                  /* before it goes out: from here on no look reads a register */
        single_pass_api.users_remove(units);
        return 1;
    }
    /* Canon's function answers nothing, so the numbers are asked: a unit of our list without any user says that ours has not gone in */
    single_pass_api.users_add(units);
    for (uint32_t unit = 0; unit < ENGINE_UNITS; unit++)
        if (own[unit] && !WORD(ENGINE_USERS + 4u * unit)) {
            single_pass_api.users_remove(units);     /* the other units may have it, and nobody would take it out later. A number that is 0 stays 0 there */
            return 0;
        }
    door_power = 1u;
    return 1;
}

/* Keeps the longest time of a piece of work. Only our task writes here */
static void single_pass_door_piece_note(enum pass_piece which, uint32_t us)
{
    if (us > door_longest[which])
        door_longest[which] = us;
}

uint32_t single_pass_door_claim_begin(void)
{
    const uint32_t before = single_pass_api.quiet();
    door_claimed_at = single_pass_door_time_read();
    return before;
}

void single_pass_door_claim_end(uint32_t before)
{
    const uint32_t end = single_pass_door_time_read();
    single_pass_api.loud(before);
    single_pass_door_piece_note(PASS_PIECE_CLAIM, end - door_claimed_at);
}

void single_pass_door_reader_open(const struct pass_words *words)
{
    uint32_t columns = words->reader.line_bytes / LIVE_PICTURE_PIXEL_BYTES;
    uint32_t sizes[12];                   /* Canon's description of a picture. Ours is one block without gaps: only its columns and lines are not 0 */
    single_pass_words_clear(sizes, sizeof sizes);
    sizes[2] = columns;
    sizes[6] = words->reader.last_line + 1u;
    /* Canon's own order for a channel. Nothing is read yet: that begins with the trigger in single_pass_door_start_if_still_good() */
    single_pass_api.reader_prepare(READER_CHANNEL);
    single_pass_api.reader_address(READER_CHANNEL, 0u, words->reader.address, WINDOW);
    single_pass_api.reader_sizes(READER_CHANNEL, PICTURE_FORMAT, columns, sizes);
    single_pass_api.reader_mode(READER_CHANNEL, 0u);
    single_pass_api.reader_format(READER_CHANNEL, PICTURE_FORMAT, words->reader.colours);
    single_pass_api.reader_reset(READER_CHANNEL);
}

void single_pass_door_reader_reset(void)
{
    single_pass_api.reader_reset(READER_CHANNEL);
}

uint32_t single_pass_door_longest_read(enum pass_piece which)
{
    return door_longest[which];
}

enum pass_start single_pass_door_start_if_still_good(const struct pass_look *wanted, int (*is_stop_wanted)(void))
{
    struct pass_look *const now = &door_look;                                 /* both looks read into the same place */
    struct pass_misfit misfit;
    /* The long look with the interrupts on. It finds what has moved already, and it counts the channels with our partner: Canon fills that table once at its
     * start, so the number is used again below, where counting would take too long */
    uint32_t begin = single_pass_door_time_read();
    single_pass_door_look_read(now);
    single_pass_door_piece_note(PASS_PIECE_LOOK_BEFORE, single_pass_door_time_read() - begin);
    if (single_pass_look_why_moved(now, wanted, &misfit) != PASS_FREE)
        return PASS_START_MOVED;
    uint32_t partner_channels = now->reader.partner_channels;                 /* the next look clears the place */
    /* Interrupts of this core off, from the second look to the trigger: nothing of Canon's on this core can come between "all is good" and the start.
     * What the other core does in these few us is not kept out. Canon's handlers wait meanwhile, so the piece has a limit of 40 us and is measured */
    uint32_t before = single_pass_api.quiet(), off = single_pass_door_time_read();
    single_pass_door_look_fill(now, partner_channels);
    uint32_t read = single_pass_door_time_read();
    enum pass_start start = single_pass_look_why_moved(now, wanted, &misfit) != PASS_FREE ? PASS_START_MOVED : PASS_START_DONE;
    if (start == PASS_START_DONE && is_stop_wanted())
        start = PASS_START_STOP_WANTED;     /* asked last: from here on only the start itself follows */
    if (start == PASS_START_DONE)
        single_pass_api.reader_start(READER_CHANNEL);
    uint32_t end = single_pass_door_time_read();
    single_pass_api.loud(before);
    single_pass_door_piece_note(PASS_PIECE_LAST_LOOK, end - off);
    single_pass_door_piece_note(PASS_PIECE_LOOK_READ, read - off);
    single_pass_door_piece_note(PASS_PIECE_LOOK_START, end - read);
    return start;
}

void single_pass_door_reader_end_finish(void)
{
    single_pass_api.reader_after_end(READER_CHANNEL);
}

int single_pass_door_reader_stop(void)
{
    /* Canon's service stops the camera when the reader has another partner than the one it knows */
    if (WORD(READER_PARTNER) != READER_PARTNER_VALUE)
        return 0;
    single_pass_api.reader_stop(READER_CHANNEL, single_pass_door_end_receive, PASS_RECEIVER_READER_ANSWER);
    return 1;
}

void single_pass_door_reader_close(void)
{
    single_pass_api.reader_control_off(READER_CHANNEL);
}

/* Is a receiver at the writer that is not ours? */
static int single_pass_door_has_writer_other(void)
{
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++) {
        uint32_t receiver = WORD(WRITER_RECEIVERS + 4u * event);
        if (receiver && receiver != single_pass_door_own_receiver_find())
            return 1;
    }
    return 0;
}

int single_pass_door_writer_receivers_remove(void)
{
    /* The interrupt of the writer belongs to this core, so its handler cannot come between the look and the empty places. An event of just now is
     * acknowledged by Canon's service: the handler finds nothing to do then. A receiver of somebody else may have come while an event was awaited */
    uint32_t before = single_pass_api.quiet(), since = single_pass_door_time_read();
    int quiet = !(WORD(WRITER_EVENTS) & WRITER_EVENT_BITS) && !single_pass_door_has_writer_other();
    if (quiet) {
        single_pass_api.writer_receiver_remove(WRITER, 1u << WRITER_EVENT_END);
        single_pass_api.writer_receiver_remove(WRITER, 1u << WRITER_EVENT_STOPPED);
    }
    uint32_t end = single_pass_door_time_read();
    single_pass_api.loud(before);
    single_pass_door_piece_note(PASS_PIECE_RECEIVERS_OUT, end - since);
    return quiet;
}

/* Does somebody else use the writer? Ours has no receiver but ours, our map, and our source or none. One without a clock is closed. @pre interrupts off */
static int single_pass_door_is_writer_lost(uint32_t start)
{
    if (single_pass_door_has_writer_other())
        return 1;
    if (!WORD(WRITER_CLOCK))
        return 0;                         /* without a clock none of its own registers may be read */
    uint32_t source = WORD(WRITER_SOURCE);
    return WORD(WRITER_ADDRESS) != start || (source && source != WRITER_SOURCE_COUNTER);
}

/* Is the writer as we left it, with nothing that waits? Its own words alone: a whole look takes too long for this piece. @pre interrupts off */
static int single_pass_door_is_writer_ours(uint32_t start)
{
    const uint32_t ours = 1u << WRITER_EVENT_END | 1u << WRITER_EVENT_STOPPED;
    if (!WORD(WRITER_CLOCK))
        return 0;                         /* without a clock none of its own registers may be read */
    if (WORD(WRITER_SOURCE) || WORD(WRITER_ADDRESS) != start || WORD(WRITER_EVENTS) & WRITER_EVENT_BITS)
        return 0;
    for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++)
        if (WORD(WRITER_RECEIVERS + 4u * event) != (ours >> event & 1u ? single_pass_door_own_receiver_find() : 0u))
            return 0;
    return 1;
}

/* The writer forgets the request, in the way of Canon's handler */
static void single_pass_door_writer_request_clear(void)
{
    /* Into the reset, the request away, out of the reset: this order is the handler's */
    for (uint32_t i = 0; i < WRITER_RESETS; i++)
        single_pass_door_register_write(WRITER_RESET, 0u);
    single_pass_door_register_write(WRITER_STOP, 0u);
    single_pass_door_register_write(WRITER_RESET, UNIT_PULSE);
}

/* Question, wait and taking back. @param off when the interrupts went off. @pre they are off */
static enum pass_question single_pass_door_question_serve(uint32_t off, uint32_t *answer_us)
{
    /* The limit counts from the moment in which the interrupts went off, because their time is what has to stay short */
    uint32_t asked_at = single_pass_door_time_read(), now = asked_at;
    single_pass_door_register_write(WRITER_STOP, 1u);
    while (now - off < WRITER_ASK_US) {
        uint32_t events = WORD(WRITER_EVENTS);
        now = single_pass_door_time_read();
        if (events & 1u << WRITER_EVENT_STOPPED) {
            *answer_us = now - asked_at;
            return PASS_QUESTION_ANSWERED;
        }
    }
    single_pass_door_writer_request_clear();
    return PASS_QUESTION_TAKEN_BACK;
}

enum pass_question single_pass_door_writer_ask(uint32_t start, uint32_t *answer_us)
{
    /* Looking and asking in one piece: Canon can open the writer on this core only, so nothing comes in between */
    enum pass_question question = PASS_QUESTION_NOT_ASKED;
    uint32_t before = single_pass_api.quiet(), off = single_pass_door_time_read();
    if (single_pass_door_is_writer_ours(start))
        question = single_pass_door_question_serve(off, answer_us);
    uint32_t end = single_pass_door_time_read();
    single_pass_api.loud(before);
    single_pass_door_piece_note(PASS_PIECE_WRITER_ASK, end - off);
    return question;
}

uint32_t single_pass_door_writer_events_end(uint32_t start, uint32_t events)
{
    uint32_t before = single_pass_api.quiet(), since = single_pass_door_time_read(), ended = 0u;
    if (!single_pass_door_is_writer_lost(start)) {
        /* Canon's service takes a receiver out and acknowledges its event. That goes for what was asked for and for all that waits now. A request that
         * still stands is taken back too: Canon could open the writer with it, and its answer would find no receiver and stop the camera */
        ended = events | (WORD(WRITER_EVENTS) & WRITER_EVENT_BITS);
        for (uint32_t event = 0; event < WRITER_RECEIVER_EVENTS; event++)
            if (ended >> event & 1u)
                single_pass_api.writer_receiver_remove(WRITER, 1u << event);
        if (WORD(WRITER_CLOCK) && WORD(WRITER_STOP))
            single_pass_door_writer_request_clear();
    }
    uint32_t end = single_pass_door_time_read();
    single_pass_api.loud(before);
    single_pass_door_piece_note(PASS_PIECE_RECEIVERS_OUT, end - since);
    return ended;
}

int single_pass_door_is_request_over(void)
{
    uint32_t before = single_pass_api.quiet();
    int over = WORD(WRITER_CLOCK) && !WORD(WRITER_STOP);
    single_pass_api.loud(before);
    return over;
}

int single_pass_door_reader_receiver_remove(void)
{
    /* While the interrupt belongs to the other core alone, the receiver has to stay in */
    uint32_t cores = single_pass_read_interrupt_find(INTERRUPT_READER).cores;
    if (cores && !(cores & 1u << CORE))
        return 0;
    single_pass_api.reader_receivers_remove(READER_CHANNEL);
    return 1;
}

void single_pass_door_receiver_enter(enum pass_receiver which)
{
    uint32_t event = which == PASS_RECEIVER_WRITER_END ? WRITER_EVENT_END : WRITER_EVENT_STOPPED;
    if (which == PASS_RECEIVER_READER_END)
        single_pass_api.reader_end_receiver_set(READER_CHANNEL, single_pass_door_end_receive, which);
    else
        single_pass_api.writer_receiver_set(WRITER, 1u << event, single_pass_door_end_receive, which);
}

int single_pass_door_counter_receiver_enter(int first)
{
    /* Only once: the receiver stays between two counts. Then both words are read back, for Canon may have put its own there meanwhile */
    if (first)
        single_pass_api.counter_receiver_set(COUNTER, COUNTER_EVENT, single_pass_door_own_receiver_find(), PASS_RECEIVER_COUNTER_EMPTY);
    return WORD(COUNTER_RECEIVER_IN) == single_pass_door_own_receiver_find() &&
           WORD(COUNTER_RECEIVER_ARGUMENT) == PASS_RECEIVER_COUNTER_EMPTY;
}

uint32_t single_pass_door_receiver_count(enum pass_receiver which)
{
    return door_ends[which];
}

/* The semaphore that wakes our task, made once. @return 0: Canon has none for us, the next call tries once more */
int single_pass_door_wake_make(void)
{
    if (!door_wake) {
        uint32_t semaphore = single_pass_api.semaphore_make("SinglePass", 0u);
        door_wake = semaphore & 1u ? 0u : semaphore;          /* an odd number is Canon's fault code, no handle */
    }
    return door_wake != 0u;
}

void single_pass_door_core_go(uint32_t core)
{
    single_pass_api.to_core(core);
}

uint32_t single_pass_door_core_find(void)
{
    return single_pass_api.core();
}

void single_pass_door_receiver_wait(void)
{
    (void)single_pass_api.semaphore_take(door_wake, TICK_MS);              /* it only wakes: whether an end came say the counts */
}

void single_pass_door_sleep(uint32_t ms)
{
    single_pass_api.sleep(ms);
}

uint32_t single_pass_door_time_read(void)
{
    return 0u - WORD(CANON_MICROSECOND_TIMER);              /* it counts down */
}

#ifdef OBSERVER_FIRMWARE
#include "this_core.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
CODE static uint32_t native_read(uint32_t address)
{
    return WORD(address);
}
CODE static void native_write(uint32_t address, uint32_t value)
{
    WORD(address) = value;
}
/* An image for several firmwares gets its numbers at the start of the camera, and this one with them. Volatile: the compiler has to read what stands there then */
static const volatile uint32_t numbers_known DATA = CANON_FAST_MODES_KNOWN;
#define ALL_NUMBERS_KNOWN 0x384B344Bu /* "8K4K" in letters */
CODE static uint32_t native_numbers_known(void)
{
    return numbers_known == ALL_NUMBERS_KNOWN;
}
const struct single_pass_api single_pass_api DATA = {
    native_read,
    native_write,
    native_core,
    (void (*)(uint32_t))CANON_TASK_TO_CORE,
    native_quiet,
    native_loud,
    (void (*)(uint32_t))CANON_SLEEP_MS,
    (uint32_t(*)(const char *, uint32_t))CANON_SEMAPHORE_CREATE,
    (int (*)(uint32_t, uint32_t))CANON_SEMAPHORE_TAKE,
    (int (*)(uint32_t))CANON_SEMAPHORE_GIVE,
    (void (*)(uint32_t, void (*)(uint32_t, uint32_t), uint32_t))CANON_AREA_ASK,
    (void (*)(uint32_t, void (*)(uint32_t), uint32_t))CANON_AREA_RETURN,
    (uint64_t(*)(uint32_t, uint32_t, uint32_t))CANON_AREA_ADDRESS,
    (uint32_t(*)(uint32_t, uint32_t))CANON_AREA_SIZE,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MEMORY_COPY,
    (int32_t(*)(uint32_t *, uint32_t, uint32_t, uint32_t, uint32_t))CANON_MAP_CPU_BUFFER,
    (int32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_UNMAP_CPU_BUFFER,
    (void (*)(const uint32_t *))CANON_UNIT_USERS_ADD,
    (void (*)(const uint32_t *))CANON_UNIT_USERS_REMOVE,
    (void (*)(uint32_t))CANON_READER_PREPARE,
    (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_READER_ADDRESS,
    (void (*)(uint32_t, uint32_t, uint32_t, const uint32_t *))CANON_READER_SIZES,
    (void (*)(uint32_t, uint32_t))CANON_READER_MODE,
    (void (*)(uint32_t, uint32_t, uint32_t))CANON_READER_FORMAT,
    (void (*)(uint32_t))CANON_READER_RESET,
    (void (*)(uint32_t))CANON_READER_START,
    (void (*)(uint32_t))CANON_READER_AFTER_END,
    (void (*)(uint32_t, void (*)(uint32_t), uint32_t))CANON_READER_STOP,
    (void (*)(uint32_t))CANON_READER_CONTROL_OFF,
    (void (*)(uint32_t, void (*)(uint32_t), uint32_t))CANON_READER_END_RECEIVER_SET,
    (void (*)(uint32_t))CANON_READER_RECEIVERS_REMOVE,
    (void (*)(uint32_t, uint32_t, void (*)(uint32_t), uint32_t))CANON_WRITER_RECEIVER_SET,
    (void (*)(uint32_t, uint32_t))CANON_WRITER_RECEIVER_REMOVE,
    (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_COUNTER_RECEIVER_SET,
    native_numbers_known,
};
#endif
