/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: Canon's waveform unit while it is open (waveform_driver.h). Takes it over from Canon, gives it its settings and the memory for the
 * next map, and stops it.
 *
 * Canon opens and closes the unit with the live view; in between it is ours. Each function does one thing and returns; what comes next is up to
 * scopes.c. The bindings to Canon's functions for the unit and for the layer are here too.
 *
 * A call for a closed unit stops the camera, and Canon can close it at any moment. Canon does that in a task that is bound to core 1. So the worker
 * goes to core 1 for each function here that calls the unit, and there tell() asks and calls with the interrupts off: Canon's task cannot run
 * between the answer and the end of the call. Then the worker goes back to core 0. */
#include "waveform_driver.h"
#ifdef R5_SINGLE_PASS
#include "single_pass_diagram.h"
#endif
#ifdef OBSERVER_FIRMWARE
#include "this_core.h"
#include "observer.h"
#include "observer-source.h"
#include "root_native.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

#define S scopes_state
#define MATRIX_UNIT 0x0B000000u /* Canon's number of the unit that gets the matrix */
#define ENABLED 0x5Cu           /* in Canon's parameters: 1 while Canon waits for the unit at every picture */
#define PARAMETERS_BYTES 0x60u
#define UNIT_CORE 1u /* where Canon's task runs that opens and closes the unit */
#define HOME_CORE 0u /* where the worker is otherwise; level_ranges_driver.c needs it there */
#ifdef R5_VIDEO_MENU
#define IS_LAST(map) ((map) == S.last[0] || (map) == S.last[1])
#endif

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE static void native_write(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}
#ifdef R5_SINGLE_PASS
static const char row[] DATA = "R5SC S=%08X W=%u R=%u V=%08X A=%u G=%u C=%u T=%u";
#else
static const char row[] DATA = "R5SC S=%u W=%u R=%u V=%08X A=%u G=%u C=%u T=%u";
#endif
CODE static void native_log(const uint32_t *w)
{
    observer_api.debug(OBSERVER_CLASS, OBSERVER_LEVEL, row, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
}
CODE static volatile uint32_t *native_map(uint32_t n)
{
    return (volatile uint32_t *)(uintptr_t)(CANON_MEMORY_WINDOW_2 + SCOPES_MAP_LOW(n));
}
const struct scopes_api scopes_api DATA = {
    native_read,
    native_write,
    native_core,
    native_quiet,
    native_loud,
    native_log,
    native_map,
    root_mod_active,
    (void (*)(uint32_t))CANON_TASK_TO_CORE,
    (void (*)(void (*)(uint32_t), uint32_t))CANON_WAVEFORM_ON_DONE,
    (void (*)(const uint32_t *))CANON_WAVEFORM_AREA,
    (void (*)(const uint32_t *))CANON_WAVEFORM_LEVELS,
    (void (*)(uint32_t, const uint32_t *))CANON_COUNTER_MATRIX,
    (void (*)(uint32_t, const uint32_t *))CANON_WAVEFORM_SPOT,
    (void (*)(uint32_t))CANON_WAVEFORM_LINE,
    (void (*)(const uint32_t *))CANON_WAVEFORM_START,
    (int (*)(const uint32_t *))CANON_WAVEFORM_LAYER_COLOUR,
    (int (*)(uint32_t, uint32_t))CANON_WAVEFORM_LAYER_OPACITY,
    (int (*)(const uint32_t *))CANON_WAVEFORM_LAYER_SHOW,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DISPLAY_LAYER_ON,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_DISPLAY_LAYER_OFF,
#ifdef R5_VIDEO_MENU
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_FINDER_LAYER_ON,
    (uint32_t(*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_FINDER_LAYER_OFF,
#endif
};
#endif

/* The other core sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

CODE static uint32_t word(uint32_t address)
{
    return scopes_api.read(address);
}

/* Width or height of the live picture. Canon has it in strips: first, each between, last, number of the last. */
CODE static uint32_t length(uint32_t at)
{
    const uint32_t last = word(at + 12u);
    return word(at + 8u) + (last ? word(at) + word(at + 4u) * (last - 1u) : 0u);
}

CODE static uint32_t unit_open(void)
{
    return word(CANON_LIVE_UNITS + 0x08u) >> 25 & 1u;
}

/* 1: the unit may write into memory window 2. Canon keeps the rights byte by byte, and loads its lists for the live view with
 * memory configuration 1. */
CODE static uint32_t may_write(void)
{
    return word(CANON_MEMORY_CONFIG) == 1u && (word(CANON_WAVEFORM_MEMORY_RIGHT) >> 8 & 0xFFu) == 1u;
}

/* The number of the last opening with the unit. What the hook wrote before it is seen after this look. */
CODE uint32_t waveform_last_opening(void)
{
    return __atomic_load_n(&scopes_opening.given, __ATOMIC_ACQUIRE);
}

/* 1: the unit is open, and it is still the opening that the worker knows. Canon can close the live view and open it again on the other
 * core at any moment. So alone this is good for a decision, never for a call: that is what tell() is for. */
CODE uint32_t waveform_ours(void)
{
    const uint32_t open = unit_open();
    BARRIER(); /* the number after the look at the unit: the hook writes it before Canon opens the unit */
    return open && waveform_last_opening() == S.opening;
}

/* ---- a call for the unit ---- */

/* From here to at_home() the worker is on the core of Canon's task that closes the unit. Canon's function binds the task that calls it to a core. It
 * must have the interrupts on, and never take the core that it gives back as its answer: that is -1 for a task without one, and stops the camera. */
CODE static void at_unit(void)
{
    scopes_api.to_core(UNIT_CORE);
}
CODE static void at_home(void)
{
    scopes_api.to_core(HOME_CORE);
    S.away = scopes_api.core() != HOME_CORE; /* never seen; the next look tries again, because false color works on core 0 only */
}

/* 1: on the right core, and the unit is open and ours. It stays so while the interrupts of this core are off. A wrong core is counted, and
 * the next tick asks again. */
CODE static uint32_t held_open(void)
{
    if (scopes_api.core() != UNIT_CORE) {
        ++S.elsewhere;
        return 0u;
    }
    return waveform_ours();
}

/* What a call tells the unit */
enum { TELL_WHOM, TELL_AREA, TELL_LEVELS, TELL_MATRIX, TELL_SPOT, TELL_LINE, TELL_MAP, TELL_STOP };

/* Canon's interrupt calls it at the end of each map. It only counts, and nobody else writes this number. */
CODE static void map_done(uint32_t argument)
{
    (void)argument;
    ++S.done;
}

CODE static void call(uint32_t what, const uint32_t *words)
{
    switch (what) {
    case TELL_WHOM: scopes_api.on_done(map_done, 0u); break;
    case TELL_AREA: scopes_api.area(words); break;
    case TELL_LEVELS: scopes_api.levels(words); break;
    case TELL_MATRIX: scopes_api.matrix(MATRIX_UNIT, words); break;
#ifdef R5_VIDEO_MENU
    case TELL_SPOT: scopes_api.spot(S.plan.spot, S.plan.spot ? S.plan.edges : 0); break;
    case TELL_LINE: scopes_api.line(S.plan.line); break;
#else
    case TELL_SPOT: scopes_api.spot(0u, 0); break;
    case TELL_LINE: scopes_api.line(0u); break;
#endif
    default: scopes_api.start(words); break; /* a map, or nothing */
    }
}

/* The question and one call in one piece, between at_unit() and at_home(). 0: not called. An address of a map also needs the right to write: without
 * it Canon stops the camera too. Only one call, so that Canon's interrupts wait no longer than that; the longest time goes into the log. */
CODE static uint32_t tell(uint32_t what, const uint32_t *words)
{
    const uint32_t before = scopes_api.quiet(), from = word(CANON_MICROSECOND_TIMER);
    const uint32_t good = held_open() && (what != TELL_MAP || may_write());
    if (good)
        call(what, words);
    const uint32_t took = from - word(CANON_MICROSECOND_TIMER); /* it counts down */
    scopes_api.loud(before);
    if (took > S.longest)
        S.longest = took;
    return good;
}

/* ---- looking ---- */

/* Canon's place in its ring of pictures: 0, 1, 2, 0, ... */
CODE static void count_picture(void)
{
    const uint32_t place = word(CANON_LIVE_UNITS);
    S.pictures += place != S.place;
    S.place = place;
}

CODE void waveform_look(struct waveform_live *live)
{
    if (S.away)
        at_home();
    live->open = unit_open();
    live->joined = word(CANON_LIVE_UNITS + 0x58u) >> 4 & 1u;
    live->input = word(CANON_WAVEFORM_INPUT);
    live->right = may_write();
    live->width = length(CANON_LIVE_PICTURE_SIZE);
    live->height = length(CANON_LIVE_PICTURE_SIZE + 16u);
    count_picture();
}

/* The lines and Canon's calls take a while, and Canon can have opened another live view meanwhile or changed its size */
CODE uint32_t waveform_same_picture(void)
{
#ifdef R5_SINGLE_PASS
    if (single_pass_diagram_state.here) /* the unit is closed, and the picture has the same size in all these live views */
        return word(CANON_LIVE_PATH) == 2u;
#endif
    return length(CANON_LIVE_PICTURE_SIZE) == S.width && length(CANON_LIVE_PICTURE_SIZE + 16u) == S.height && waveform_ours();
}

/* ---- taking it over from Canon ---- */

/* Writes 0 over the 1 in Canon's parameters, but not over the 1 of a new opening. Canon prepares a live view on the same core as it closes
 * one, so here too nothing comes between the question and the write. The hook gives each preparation a number before Canon writes its 1. */
CODE static void clear_enabled(uint32_t parameters)
{
    at_unit();
    const uint32_t before = scopes_api.quiet();
    if (held_open() && scopes_opening.asked == S.opening && word(CANON_LIVE_PARAMETERS) == parameters && word(parameters + ENABLED) == 1u) {
        scopes_api.write(parameters + ENABLED, 0u);
        S.left = 1u;
    }
    scopes_api.loud(before);
    at_home();
}

/* Canon waits for the unit at every picture. When the unit is ours, a late map must not hold up the live view, so its word in
 * Canon's parameters goes back to 0. Returns 0 when these are not the parameters that we know, and writes nothing then. */
CODE uint32_t waveform_leave(void)
{
    const uint32_t parameters = word(CANON_LIVE_PARAMETERS);
    if (parameters != scopes_opening.parameters || !scopes_pointer_ok(parameters, PARAMETERS_BYTES))
        return 0u;
    const uint32_t enabled = word(parameters + ENABLED);
    if (enabled == 1u)
        clear_enabled(parameters);
    /* 0 is right only when it was our own write in this opening */
    return enabled <= 1u && S.left;
}

CODE uint32_t waveform_report(void)
{
    at_unit();
    const uint32_t told = tell(TELL_WHOM, 0);
    at_home();
    return told;
}

/* ---- counting ---- */

/* The five settings of the unit for S.plan. Returns 0 when Canon has closed the unit meanwhile: then the rest is left out. */
CODE uint32_t waveform_set_up(void)
{
#ifdef R5_VIDEO_MENU
    const uint32_t *const levels = S.plan.levels;
#else
    static const uint32_t levels[2] DATA = {0u}; /* all of them */
#endif
    at_unit();
    /* The matrix after the levels: that call loads the matrix of BT.601 */
    const uint32_t all = tell(TELL_AREA, S.plan.area) && tell(TELL_LEVELS, levels) && tell(TELL_MATRIX, scopes_matrix) && tell(TELL_SPOT, 0) &&
                         tell(TELL_LINE, 0);
    at_home();
    return all;
}

/* The unit counts the next pictures into the map behind S.writing. Returns 0 and changes nothing when the unit has lost its right to
 * write or is closed. waveform_look() has asked before, but that was some calls ago. */
CODE uint32_t waveform_write_next(void)
{
    /* Never the map that was shown last: it can still be on the screen, also when the ones after it could not be shown */
#ifdef R5_VIDEO_MENU
    uint32_t map = (S.writing + 1u) % SCOPES_MAPS;
    while (IS_LAST(map)) /* two of the three others at most */
        map = (map + 1u) % SCOPES_MAPS;
#else
    const uint32_t behind = (S.writing + 1u) % SCOPES_MAPS;
    const uint32_t map = behind == S.last ? (behind + 1u) % SCOPES_MAPS : behind;
#endif
    const uint32_t block[6] = {S.plan.area[7], 0u, SCOPES_MAP_LOW(map), SCOPES_MAP_HIGH, 0u, 0u};
    at_unit();
    const uint32_t given = tell(TELL_MAP, block);
    at_home();
    if (given) {
        S.writing = map;
        S.to_stop = 0u;
    }
    return given;
}

/* No address any more, so the unit takes in no new picture. The one at work may still write: two pictures later all is quiet. A closed unit has
 * no address, so nothing is left to do then. When the worker was not on the right core, scopes.c has to call this again. */
CODE void waveform_stop(void)
{
    static const uint32_t nothing[6] DATA = {0u};
    at_unit();
    const uint32_t told = tell(TELL_STOP, nothing);
    at_home();
    S.to_stop = !told && waveform_ours();
    count_picture(); /* one that began since the last look, but before the stop, is none of the two */
}
