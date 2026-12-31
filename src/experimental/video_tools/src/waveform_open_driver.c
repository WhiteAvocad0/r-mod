/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hardware driver: may Canon open its waveform unit together with the live view? Without a yes the unit is never on. Part of --scopes (waveform_driver.h).
 *
 * Canon prepares the live view on its display task and writes "no waveform" into its parameters. The hook asks here first. The
 * conditions are what the camera shows before the first opening of the unit and after a closing. The table is read twice, because
 * Canon works on meanwhile. Nothing of Canon's is written: the answer alone decides, and any doubt is a no. */
#include "scopes.h"
#include "video_menu.h"
#ifdef R5_SINGLE_PASS
#include "single_pass.h"
#include "single_pass_diagram.h"
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct scopes_opening scopes_opening;
#define O scopes_opening
/* The other core sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

CODE static uint32_t word(uint32_t address)
{
#ifdef R5_SINGLE_PASS
    /* Our own receiver stays at the counter between two counts. When nothing of a count is open it is as good as Canon's, which takes its place back */
    return (address == CANON_COUNTER_RECEIVER ? single_pass_receiver_look : scopes_api.read)(address);
#else
    return scopes_api.read(address);
#endif
}
#ifdef R5_SINGLE_PASS
typedef uint8_t group_seen; /* the question with that look has to fit on Canon's stack */
#else
typedef uint32_t group_seen;
#endif

#define IN_PARAMETERS 0x100u /* "address" is an offset in Canon's parameters, which have 0x60 bytes */
#define PARAMETERS_BYTES 0x60u
#define KIND 0x1Cu     /* offset of the kind of picture: 3, or 1 for RAW, log and HDR PQ */
#define ANY UINT32_MAX /* expected: not 0, and the same at the second look */
#define USERS(unit) (CANON_UNIT_USERS + 4u * (unit))
/* Interrupts by number: handler and argument, and behind all of them two bits each for the cores */
#define HANDLER(number) (CANON_INTERRUPT_HANDLERS + 8u * (number))
#define CORES(number) (CANON_INTERRUPT_HANDLERS + 0x1600u + 4u * ((number) / 16u))
#define COUNTED 0x1C5u /* the counter is empty */
#define WRITTEN 0x185u /* a map is finished */
/* Bits of the table: this word belongs to one of the two interrupts, so it has one value before the first opening of the unit
 * and another one after it, together with the others of its interrupt */
enum { ALWAYS, OF_COUNTED, OF_WRITTEN };

static const struct condition {
    uint32_t address, first, later;
    uint32_t group;
} conditions[] DATA = {
    {IN_PARAMETERS | 0x18u, 0u, 0u, ALWAYS},
    {IN_PARAMETERS | 0x10u, 0x57u, 0u, ALWAYS},
    {IN_PARAMETERS | 0x14u, 13u, 0u, ALWAYS},
    {IN_PARAMETERS | 0x3Cu, 13u, 0u, ALWAYS},
    {IN_PARAMETERS | 0x5Cu, 0u, 0u, ALWAYS},
    /* The units on the way from the picture to the diagram are on, for Canon's own work */
    {USERS(8u), ANY, 0u, ALWAYS},
    {USERS(3u), ANY, 0u, ALWAYS},
    {USERS(9u), ANY, 0u, ALWAYS},
    {USERS(4u), ANY, 0u, ALWAYS},
    /* No picture is at work, and the trigger is the one of the live view */
    {CANON_LIVE_FRAME_AT_WORK, 0u, 0u, ALWAYS},
    {CANON_LIVE_TRIGGER, CANON_LIVE_TRIGGER_REGISTER, 0u, ALWAYS},
    /* Nobody but Canon's own code of the unit has the two interrupts and their receivers */
    {HANDLER(COUNTED), 0u, CANON_COUNTER_INTERRUPT, OF_COUNTED},
    {HANDLER(COUNTED) + 4u, 0u, 0u, ALWAYS},
    {CORES(COUNTED), 0u, 2u, OF_COUNTED},
    {HANDLER(WRITTEN), 0u, CANON_WAVEFORM_INTERRUPT, OF_WRITTEN},
    {HANDLER(WRITTEN) + 4u, 0u, 0u, ALWAYS},
    {CORES(WRITTEN), 0u, 2u, OF_WRITTEN},
    {CANON_WAVEFORM_RECEIVER, 0u, 0u, ALWAYS},
    {CANON_COUNTER_RECEIVER, 0u, CANON_COUNTER_EMPTY, OF_COUNTED},
    /* The unit is closed, and no photo is taken or written */
    {CANON_LIVE_UNITS + 8u, 0u, 0u, ALWAYS},
    {CANON_WAVEFORM_INPUT + 0x20u, 0u, 0u, ALWAYS},
    {CANON_JOB_STATE_MAIN, 0u, 0u, ALWAYS},
    {CANON_JOB_STATE_SUB, 0u, 0u, ALWAYS},
};
#define CONDITIONS (sizeof conditions / sizeof *conditions)
#define NO_KIND (CONDITIONS + 1u)  /* .refused: the kind of picture is not known */
#define NO_CALLER (CONDITIONS + 2u) /* another core, or other parameters than Canon's */
#define MIXED (CONDITIONS + 3u)    /* the words of the two interrupts do not belong together, or one has changed meanwhile */

/* The answer of the hook. "answered" goes last: who sees it sees the other words of this opening too. */
CODE static uint32_t answer(uint32_t yes)
{
    __atomic_store_n(&O.answered, O.asked, __ATOMIC_RELEASE);
    return yes;
}

CODE static uint32_t no(uint32_t why, uint32_t value)
{
    O.value = value;
    O.refused = why;
    return answer(0u);
}

/* The choice is read here and not by the worker, because SET can have changed it since the worker's last tick. 0 is not known yet: Canon
 * opens the live view half a second after the start, but the file on the card is read later. Then the unit may be opened, or there would
 * be no diagram before the next live view. Nothing is shown until then. */
CODE uint32_t scopes_chosen(void)
{
#ifdef R5_QUICK_ROW
    return 1u; /* the quick row can switch the diagram on at any moment, and an open unit that nobody starts counts nothing */
#else
    const uint32_t choice = video_choice_state.choice;
    return !choice || (choice & VIDEO_SCOPE);
#endif
}

/* The worker allows it, and a diagram is chosen */
CODE static uint32_t wanted(void)
{
    return O.wanted && scopes_chosen();
}

/* One word of the table. Of the word with the cores only the two bits of our interrupt, which both end in 5. */
CODE static uint32_t condition_read(const struct condition *c, uint32_t parameters)
{
    if (c->address < IN_PARAMETERS + PARAMETERS_BYTES)
        return word(parameters + (c->address & ~IN_PARAMETERS));
    const uint32_t value = word(c->address);
    return c->address == CORES(COUNTED) || c->address == CORES(WRITTEN) ? value >> 10 & 3u : value;
}

/* What the first look has found */
struct look {
    uint32_t users[4];
    group_seen later[3]; /* for each group: 1 the unit was open before, 0 never, 2 not known yet */
};

CODE static uint32_t kind_ok(uint32_t parameters)
{
    const uint32_t kind = word(parameters + KIND);
    return kind == 3u || kind == 1u ? 1u : no(NO_KIND, kind);
}

/* The first look, and the second one, which has to find the same again. 1, or 0 with the reason noted. */
CODE static uint32_t all_right(uint32_t parameters, struct look *look, uint32_t second)
{
    uint32_t users = 0u;
    for (uint32_t i = 0u; i < CONDITIONS; ++i) {
        const struct condition *c = &conditions[i];
        const uint32_t value = condition_read(c, parameters);
        uint32_t wanted = c->first;
        if (c->group != ALWAYS) {
            if (look->later[c->group] == 2u) /* its first word decides for the others */
                look->later[c->group] = value != c->first;
            wanted = look->later[c->group] ? c->later : c->first;
        } else if (c->first == ANY) {
            if (!second)
                look->users[users] = value;
            wanted = value ? look->users[users++] : ANY;
        }
        if (value != wanted)
            return no(second ? MIXED : i + 1u, second ? i + 1u : value);
    }
    return kind_ok(parameters);
}

CODE uint32_t scopes_may_open(uint32_t parameters, uint32_t zero, uint32_t one)
{
    ++O.asked;
    BARRIER(); /* the worker sees that the hook is at work before any other word changes */
#ifdef R5_SINGLE_PASS
    single_pass_diagram_stop();
#endif
    if (!scopes_api.active() || !wanted())
        return no(0u, 0u);
    /* Canon does this on the second core, with these registers, for its one object of parameters */
    if (scopes_api.core() != 1u || zero || one != 1u || parameters != word(CANON_LIVE_PARAMETERS) ||
        !scopes_pointer_ok(parameters, PARAMETERS_BYTES))
        return no(NO_CALLER, parameters);
    struct look look; /* field by field: "= {...}" would call memset(), which no image has */
    look.later[OF_COUNTED] = look.later[OF_WRITTEN] = 2u;
    if (!all_right(parameters, &look, 0u))
        return 0u;
    if (look.later[OF_WRITTEN] && !look.later[OF_COUNTED])
        return no(MIXED, 0u); /* nobody leaves the two like that */
    if (!all_right(parameters, &look, 1u))
        return 0u;
    if (!wanted()) /* the yes may have been taken back meanwhile */
        return no(0u, 0u);
    O.parameters = parameters;
    O.refused = O.value = 0u;
    __atomic_store_n(&O.given, O.asked, __ATOMIC_RELEASE); /* who sees the new number sees the parameters too */
    return answer(1u);
}
