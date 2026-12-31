/* SPDX-License-Identifier: GPL-2.0-or-later */

/* single_pass_read.h: collects the words that single_pass_look.h judges, out of Canon's memory and out of the registers. Reads only, changes nothing, needs no lock:
 * Canon may change a word in between, that is why everything is looked at more than once. Any task, also with interrupts off. */
#ifndef SINGLE_PASS_READ_H
#define SINGLE_PASS_READ_H
#include <stdint.h>
#include "single_pass_look.h"
#include "single_pass_door.h"

/* What only the door knows and a look needs */
struct pass_own {
    uint32_t receiver;                    /* address of our receiver as Canon keeps it, with its lowest bit; its argument is enum pass_receiver */
    uint32_t ends;                        /* how often it was called so far */
    uint32_t power;                       /* 1: we are a user of the units */
    uint32_t area;                        /* 1: Canon's work memory is ours */
    uint32_t partner_channels;            /* how many channels have our reader's partner, when a look some us ago has just counted them: taken as it is. 0: count now */
};

/** @brief Fills a look with the words in memory. The registers stay 0 and "taken" 0 */
void single_pass_read_look_fill(struct pass_look *look, const struct pass_own *own);
/** @brief Fills in only what single_pass_look_may_copy() asks: does the copy engine have its rights now? A dozen words, the rest of the look is untouched */
void single_pass_read_rights_fill(struct pass_look *look);
/** @brief Adds the registers, when our own user of the units is in and they have their power. Who keeps them on is read anew directly before. @pre the
 *  interrupts of this core are off: a task that came in between could switch the clock of a single unit */
void single_pass_read_registers_add(struct pass_look *look);
/** @brief Finds Canon's newest live picture that is surely whole. @return 0: there is none now */
int single_pass_read_picture_find(struct pass_picture *picture);
/** @brief Handler and owners of an interrupt. @param number of Canon's interrupt, for example INTERRUPT_READER */
struct pass_interrupt single_pass_read_interrupt_find(uint32_t number);
#endif
