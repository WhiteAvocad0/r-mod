/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Canon's waveform unit with a mind of its own, for tests of waveform_driver.c: it can be closed, and opened again, at any moment at which the
 * camera could do it.
 *
 * A moment is each call of a function behind scopes_api. Canon's task runs on core 1, so nothing happens there while the code under test is on core 1
 * with the interrupts off. A call that would stop the camera is counted in "faults" and not carried out. One file of a test program includes this. */
#ifndef VIDEO_TOOLS_CANON_UNIT_H
#define VIDEO_TOOLS_CANON_UNIT_H
#include "support/canon_memory.h"

#include <functional>
#include <string>

extern "C" {
#include "waveform_driver.h"
}

class CanonUnit {
public:
    static constexpr uint32_t OPEN = 1u << 25, PARAMETERS = 0x40000u, ENABLED = PARAMETERS + 0x5Cu, RIGHT = 0x100u, NEVER = ~0u;
    uint32_t core = 0u;                /* where the worker is */
    uint32_t stuck_on = NEVER;         /* Canon's function has no effect: the worker is on this core for ever */
    bool quiet = false, clock = true;
    uint32_t moment = 0u, close_at = NEVER;
    bool open_again = false;           /* right after it was closed */
    int faults = 0;                    /* the camera would have stopped */
    std::string trace;                 /* what the worker did: > < to core 1 and back, ( ) interrupts off and on, a letter for each call */
    std::vector<uint32_t> map;         /* the last address */
    std::pair<uint32_t, const uint32_t *> spot;
    void (*done)(uint32_t) = nullptr;
    std::function<void()> at_moment;   /* what else Canon does, on any core */

    void live_view()
    {
        *this = CanonUnit();
        canon_memory().clear();
        canon_memory()[CANON_LIVE_UNITS + 8u] = OPEN;
        canon_memory()[CANON_MEMORY_CONFIG] = 1u;
        canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] = RIGHT;
        canon_memory()[CANON_LIVE_PARAMETERS] = PARAMETERS;
        canon_memory()[ENABLED] = 1u;
    }
    void close()
    {
        canon_memory()[CANON_LIVE_UNITS + 8u] = 0u;
        clock = false;
        if (open_again)
            open();
    }
    void open()
    {
        scopes_opening.asked = scopes_opening.asked + 1u;
        scopes_opening.parameters = PARAMETERS;
        scopes_opening.given = scopes_opening.asked;
        canon_memory()[ENABLED] = 1u;
        canon_memory()[CANON_LIVE_UNITS + 8u] = OPEN;
        clock = true;
    }
    void next_moment()
    {
        if (at_moment)
            at_moment();
        if (core == 1u && quiet)
            return; /* Canon's task has to wait */
        if (moment++ >= close_at) {
            close_at = NEVER;
            close();
        }
    }
    void call(char name, bool needs_clock, uint32_t opening_of_words)
    {
        next_moment();
        trace += name;
        faults += needs_clock && (!clock || opening_of_words != scopes_opening.given);
    }
};

inline CanonUnit &canon_unit()
{
    static CanonUnit unit;
    return unit;
}

extern "C" {
#ifndef CANON_UNIT_WITH_SCOPES /* 1: scopes.c is in the test program, and has it */
struct scopes_state scopes_state;
#endif
struct scopes_opening scopes_opening;
const uint32_t scopes_matrix[13] = {};
uint32_t scopes_pointer_ok(uint32_t pointer, uint32_t) { return pointer >= 0x1000u && !(pointer & 3u); }
const struct scopes_api scopes_api = [] {
    struct scopes_api api = {};
    api.read = [](uint32_t address) {
        canon_unit().next_moment();
        return canon_memory().read(address);
    };
    api.write = [](uint32_t address, uint32_t value) {
        canon_unit().next_moment();
        canon_memory().write(address, value);
    };
    api.core = [] { return canon_unit().core; };
    api.quiet = [] {
        CanonUnit &unit = canon_unit();
        unit.next_moment();
        const uint32_t before = unit.quiet ? 0x600000D3u : 0x60000013u;
        unit.quiet = true;
        unit.trace += '(';
        return before;
    };
    api.loud = [](uint32_t before) {
        CanonUnit &unit = canon_unit();
        unit.quiet = before & 0x80u;
        unit.trace += ')';
        unit.next_moment();
    };
    api.to_core = [](uint32_t core) {
        CanonUnit &unit = canon_unit();
        EXPECT_FALSE(unit.quiet) << "Canon's function stops the camera with the interrupts off";
        unit.next_moment();
        unit.core = unit.stuck_on == CanonUnit::NEVER ? core : unit.stuck_on;
        unit.trace += core ? '>' : '<';
    };
    api.active = [] { return 1u; };
    api.log = [](const uint32_t *) {};
    api.map = [](uint32_t) { return static_cast<volatile uint32_t *>(nullptr); };
    api.on_done = [](void (*done)(uint32_t), uint32_t) {
        canon_unit().call('d', false, 0u);
        canon_unit().done = done;
    };
    api.area = [](const uint32_t *) { canon_unit().call('a', true, scopes_state.opening); };
    api.levels = [](const uint32_t *) { canon_unit().call('v', true, scopes_state.opening); };
    api.matrix = [](uint32_t, const uint32_t *) { canon_unit().call('m', true, scopes_state.opening); };
    api.spot = [](uint32_t select, const uint32_t *edges) {
        canon_unit().call('s', true, scopes_state.opening);
        canon_unit().spot = {select, edges};
    };
    api.line = [](uint32_t) { canon_unit().call('l', true, scopes_state.opening); };
    api.start = [](const uint32_t *words) {
        CanonUnit &unit = canon_unit();
        const bool address = words[2];
        unit.call(address ? 'w' : 'x', address, scopes_state.opening);
        unit.faults += address && ((canon_memory()[CANON_WAVEFORM_MEMORY_RIGHT] >> 8 & 0xFFu) != 1u || canon_memory()[CANON_MEMORY_CONFIG] != 1u);
        unit.map.assign(words, words + 6);
    };
    return api;
}();
}
#endif
