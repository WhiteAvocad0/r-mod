/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_look.h: may we count a picture now, or does Canon need a part of the hardware? Pure, any task: it only judges what was read before.
 *
 * Words: a "look" is everything that was read at one moment. The parts of the hardware stand in single_pass_canon.h: reader, port, cutter, scaler,
 * counter, writer. A "receiver" is a function that Canon calls when a part has finished.
 *
 * A "no" is no fault: the count waits and the next look decides anew, for ever. Nothing is remembered here. */
#ifndef SINGLE_PASS_LOOK_H
#define SINGLE_PASS_LOOK_H
#include <stdint.h>
#include "single_pass_canon.h"

/* Why there is no count now. The numbers stay as they are, log rows hold them */
enum pass_why {
    PASS_FREE = 0,
    PASS_WHY_POWER_OFF = 1,               /* the camera switches off: no register may be read any more */
    PASS_WHY_NO_LIVE_VIEW = 2,
    PASS_WHY_MEMORY = 3,                  /* not the memory configuration of movie live view, or a unit has no right to its memory */
    PASS_WHY_READER = 4,                  /* somebody uses the reader */
    PASS_WHY_DRIVE_MODE = 5,              /* HDR movie: Canon opens the reader itself */
    PASS_WHY_LIVE_PATH = 6,               /* Canon's own way of the live picture is not whole */
    PASS_WHY_CANON_WAVEFORM = 7,          /* Canon's own waveform is open, it uses the same units */
    PASS_WHY_PORT = 8,
    PASS_WHY_WRITER = 9,
    PASS_WHY_UNITS = 10,                  /* cutter, scaler or counter has a source */
    PASS_WHY_LIVE_READER = 11,            /* live view does not have its own reader: playback */
    PASS_WHY_SEMAPHORE = 12,
    PASS_WHY_INTERRUPT = 13,              /* an interrupt belongs to the other core or to a function that we do not know */
    PASS_WHY_COUNTER_RECEIVER = 14,       /* the receiver of the counter is none that we know, or somebody still waits for it */
    PASS_WHY_UNPOWERED = 15,              /* a unit may have no clock, reading its registers would stop the processor */
    PASS_WHY_OUTPUTS = 16,                /* neither the way with one output nor the one with two */
    PASS_WHY_AREA = 17,                   /* Canon uses the memory that we would borrow, or waits for it */
    PASS_WHY_HDMI = 18,                   /* 4K over HDMI */
    PASS_WHY_OWN_TRACE = 19,              /* the reader does not hold what our last count left: somebody used it since */
    PASS_WHY_CHANGED = 20,                /* the two looks differ in something that has to stay the same */
    PASS_WHY_NO_NEW_PICTURE = 21,
    PASS_WHY_ORDER = 22,                  /* the hardware cannot do what was ordered, or the lent buffer does not fit */
    PASS_WHY_NOT_CHECKED = 23,            /* the long look has not passed since the last doubt about it */
    PASS_WHY_NOT_CLOSED = 24,             /* a part of ours does not stand as it must after a close */
    PASS_WHY_NO_WAKE = 25,                /* Canon has not given us the semaphore that wakes our task */
    PASS_WHY_OTHER_CORE = 26              /* the task that shall touch the hardware does not run on core 1: a receiver put in there would stop the camera */
};

struct pass_interrupt {
    uint32_t handler;                     /* 0: nobody */
    uint32_t cores;                       /* its two owner bits alone, 0: nobody, else 1 << core */
};

/* Whose receiver the counter has. Before the first two our own has to go in through Canon's service, which empties the place first */
enum pass_counter_state {
    PASS_COUNTER_OF_OTHERS,               /* no count */
    PASS_COUNTER_OF_NOBODY,               /* as after switching on */
    PASS_COUNTER_LEFT_BY_CANON,           /* Canon's own waveform was open before and nobody waits any more */
    PASS_COUNTER_OF_OURS                  /* it stays from one count to the next, until Canon's own waveform takes the place back */
};

/* What was read, only words of 32 bits: a byte of Canon's stands in a word of its own. What lies behind a pointer of Canon's is 0 when the pointer is
 * no address in RAM: every such word is a no then */
struct pass_look {
    uint32_t power_off;                   /* 1: the camera switches off */
    struct { uint32_t movie, state, pictures; } live_view;                    /* state: 3 standby, 4 clip. pictures: how many so far */
    struct { uint32_t drive_mode, recording, lines; } view;                   /* only compared: must not change during a visit */
    struct {
        uint32_t configuration, configuration_second, list_loaded;
        uint32_t right_reader, right_live_reader, right_writer, right_copy_own, right_copy_picture;
        uint32_t semaphore;               /* its handle */
        uint32_t regions_in_use, waiting; /* how many of the regions that share our area others use (our own area, while we have it, is not
                                           * counted), and for how many somebody waits */
        uint32_t display;                 /* kind of the display memory: 0 rear screen, 1 viewfinder, above it 4K over HDMI */
        uint32_t display_flags;
    } memory;
    struct {
        uint32_t hold, end_receiver, end_argument, stop_receiver, stop_argument;
        uint32_t partner, partner_channels;                                   /* its partner channel, and how many channels have this one */
        struct pass_interrupt interrupt;
        uint32_t interrupt_argument;
    } reader;
    struct { uint32_t entry, entry_state, number, flags, ending, sign_2, sign_1, sign_1_again; } live_path;     /* entry: its address */
    struct { uint32_t units_in_use, resize_mode, parts, place, one, one_zero, one_zero_second, port_mode; } outputs;
    uint32_t live_reader_receiver;
    struct {
        struct pass_interrupt interrupt;
        uint32_t receivers[WRITER_RECEIVER_EVENTS], colour_job[2];
    } writer;
    struct {
        struct pass_interrupt interrupt;
        uint32_t receiver, argument;
        uint32_t canon_waits;             /* Canon's word of its own emptying, 0: nobody waits */
    } counter;
    uint32_t users[ENGINE_UNITS];   /* how many users keep each unit powered. They have to be enough; a change alone is no reason for a no */
    uint32_t own_power;                   /* 1: one of them are we, at the moment of this look. Not read but known */
    struct {
        uint32_t receivers;               /* bit by bit (enum pass_receiver): our function stands in this place now */
        uint32_t ends;                    /* how often our receivers were called so far, all together */
    } own;
    /* From here on registers. Read them only when single_pass_look_may_read_registers() says so */
    struct {
        uint32_t taken;                   /* 1: the registers below were read */
        uint32_t reader_status, reader_enable, reader_picture_end, reader_sign;
        uint32_t port_selector, port_selector_beside, port_control, port_trigger, live_selector;
        uint32_t writer_clock, writer_control, writer_source, writer_events;
        uint32_t cutter_source, scaler_source, counter_source, counter_input_mode;
        uint32_t cutter_clock, scaler_clock, counter_clock;
        uint32_t writer_address, scaler_last_column;      /* 0 while the unit has no clock */
        /* Read only when the unit has a clock and no source, else 0: nobody asks for them then, and the last look before a start stays short */
        uint32_t cutter_control, scaler_control, counter_control;
        uint32_t cutter_size, counter_factor;             /* factor: how much Cr gives red. Canon's own waveform leaves another one behind */
    } registers;
};

/* What we know of ourselves and compare with */
struct pass_known {
    uint32_t core;                        /* 0 or 1: the one where the work with the hardware is done */
    uint32_t counter_receiver, counter_argument;                              /* our receiver at the counter */
    uint32_t counted;                     /* 1: the two words below come from our last count. After PASS_WHY_OWN_TRACE the caller sets 0 and begins
                                           * the long look again, so another user of the reader does not lock us out */
    uint32_t picture_end, sign;           /* what our last count left in the reader */
};

/* The word that did not fit, for the log. All 0 when nothing was wrong */
struct pass_misfit {
    uint32_t place;                       /* its offset in struct pass_look */
    uint32_t wanted, found;               /* wanted: one good value; where several are good, the usual one */
};

/** @brief The long look before a visit: is everything free, and calm?
 *  @pre before was read about 100 ms earlier than now
 *  @return PASS_FREE, or the first reason: from the look before, from the look now, from what has changed between them, or that no two new
 *  pictures came */
enum pass_why single_pass_look_why_not_free(const struct pass_look *now, const struct pass_look *before, const struct pass_known *known,
                                                     struct pass_misfit *misfit);

/** @brief One look alone, for the short looks during a visit. @pre none of our own parts of the hardware is open; our own power is in. @return PASS_FREE or the first reason */
enum pass_why single_pass_look_why_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit);

/** @brief The same by the words in memory alone: does live view run, and is every part free as far as the memory says? Asked before our own user of the power goes in */
enum pass_why single_pass_look_why_memory_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit);

/** @brief Is it still the live view of the look before? @return PASS_FREE or PASS_WHY_CHANGED */
enum pass_why single_pass_look_why_changed(const struct pass_look *now, const struct pass_look *before, struct pass_misfit *misfit);

/** @brief Between two steps of a count, with parts of ours open: is everything that belongs to Canon alone still as at the look before the count? It
 *  says nothing about our own parts, that is single_pass_units_are_ours(). @return PASS_FREE or the first reason */
enum pass_why single_pass_look_why_path_lost(const struct pass_look *now, const struct pass_look *before, struct pass_misfit *misfit);

/** @brief May Canon's services put receivers in now? They stop the camera when the other core has the interrupt, and a reader with another partner cannot
 *  be stopped. Also: no colour job of Canon's. Good with and without our own receivers. @return PASS_FREE or the first reason */
enum pass_why single_pass_look_why_services_refused(const struct pass_look *now, const struct pass_known *known, struct pass_misfit *misfit);

/** @brief May the copy engine work in the borrowed memory now, while parts of ours are still open? It needs its rights, and a client without one stops the
 *  camera. @return 0: no, for example in photo mode, or the camera switches off */
int single_pass_look_may_copy(const struct pass_look *now);

/** @brief Our receiver at the counter is gone: may a close go on without it? Yes when the place is nobody's or holds what Canon's own waveform leaves
 *  behind, and that waveform is closed. Else the loss would hold the close up for ever. @return 1 or 0, 0 also while ours is in */
int single_pass_look_is_counter_harmless(const struct pass_look *look, const struct pass_known *known);

/** @brief The last look directly before the start: every word must be the same, but for the number of pictures. That is stricter than the other looks, and
 *  on purpose: the look before was read some us ago, so hardly anything changes for a good reason, and a list of the words that may would have to be
 *  right in the one moment after which nothing can be taken back. A no that was not needed costs one count and one long look, a user of a unit that
 *  comes or goes just then included. @return PASS_FREE or PASS_WHY_CHANGED */
enum pass_why single_pass_look_why_moved(const struct pass_look *now, const struct pass_look *wanted, struct pass_misfit *misfit);

/** @brief After our close: does every part stand, with nobody's receiver at the writer? A receiver of Canon's at the counter is none of our business.
 *  @param gone bits (enum pass_receiver) of our receivers that must not stand anywhere any more
 *  @return PASS_FREE, PASS_WHY_UNPOWERED or PASS_WHY_NOT_CLOSED */
enum pass_why single_pass_look_why_not_closed(const struct pass_look *look, const struct pass_known *known, uint32_t gone,
                                                       struct pass_misfit *misfit);

/** @brief Whose receiver does the counter have? Says whether ours has to go in first. @return enum pass_counter_state */
enum pass_counter_state single_pass_look_counter_state_find(const struct pass_look *look, const struct pass_known *known);

/** @brief May the registers be read? A register of a unit without power stops the processor, no time limit helps. Canon takes its own users out at any moment
 *  and on any core, so only our own keeps the power: without it the answer is no. With it one user of each unit of our own list is enough, so that a close goes
 *  through in photo mode and playback too. While the camera switches off a count that is at work still reads them, to close; one that is held does not look
 *  at all then.
 *  @pre power_off, users and own_power of the look are filled. @return 1 or 0 */
int single_pass_look_may_read_registers(const struct pass_look *look);
#endif
