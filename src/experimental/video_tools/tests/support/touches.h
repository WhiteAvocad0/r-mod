/* SPDX-License-Identifier: GPL-2.0-or-later */

/* Fingers on the rear screen for a test: one event of a touch as Canon's task hands it out, with the records in Canon's memory to which it leads. */
#ifndef VIDEO_TOOLS_TOUCHES_H
#define VIDEO_TOOLS_TOUCHES_H
#include "support/canon_memory.h"

extern "C" {
#include "quick_row.h"
}

/* Canon's codes. One finger, then two */
constexpr uint32_t DOWN = 0xBFu, UP = 0xC0u, MOVED = 0xC1u, TWO_DOWN = 0xC7u, TWO_UP = 0xC8u;
constexpr uint32_t TOUCH_BYTES = 12u; /* of the first record */

struct Spot {
    uint32_t x, y; /* in 720 x 480 steps */
};

class Touches {
public:
    static constexpr uint32_t OUTER = 0x710000u, RECORD = 0x700000u;

    /* 1: this event is ours, 0: it goes on to Canon. good false: the record was used again for something else */
    uint32_t touch(uint32_t code, Spot at = {0u, 0u}, uint32_t number = 1u, bool good = true)
    {
        turn = (turn + 1u) % 8u; /* Canon uses its records in turn */
        const uint32_t outer = OUTER + 16u * turn, record = RECORD + 32u * turn;
        write(outer, record, good ? code - DOWN : 99u, number, at.y << 16 | at.x);
        return take(0u, code, outer, TOUCH_BYTES);
    }
    static void write(uint32_t outer, uint32_t record, uint32_t code, uint32_t number, uint32_t point)
    {
        CanonMemory &m = canon_memory();
        m[outer] = 0u;
        m[outer + 4u] = record;
        m[record] = code;
        m[record + 8u] = number;
        m[record + 16u] = point;
    }
    static uint32_t take(uint32_t event_class, uint32_t code, uint32_t outer, uint32_t bytes)
    {
        const uint32_t slot[4] = {event_class, code, outer, bytes};
        return quick_touch_take(slot);
    }

private:
    uint32_t turn = 0u;
};
#endif
