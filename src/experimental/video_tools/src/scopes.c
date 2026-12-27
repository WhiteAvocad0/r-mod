/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware by itself: decides, and the files that end in _driver do it.
 * Opt-in --scopes (scopes.h): from the open unit to the diagram on the screen, and back after a fault.
 *
 * Canon opens and closes the unit with the live view; in between it is ours. scopes_step() runs at every tick of the worker and
 * does at most one step. It never waits: what needs time stands in a state until enough pictures have passed, and each such state
 * has a limit. A map is shown only after its last picture has ended, and is written again only when it is off the screen. */
#include "waveform_driver.h"
#include "video_menu.h"
#ifdef R5_COUNTED
#include "counted.h"
#endif
#ifdef R5_VIDEO_MENU
#include "scopes_trace.h"
#include "video_settings.h"
#endif
#ifdef R5_SINGLE_PASS
#include "single_pass.h"
#include "single_pass_diagram.h"
#define P single_pass_diagram_state
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct scopes_state scopes_state;
#define S scopes_state
#ifdef R5_VIDEO_MENU
_Static_assert(sizeof(struct scopes_state) == 428u, "tools/scopes.py PAGE_STATE_BYTES");
#else
_Static_assert(sizeof(struct scopes_state) == 376u, "tools/scopes.py STATE_BYTES");
#endif
_Static_assert(sizeof(struct scopes_opening) == 28u, "tools/scopes.py OPENING_BYTES");

#define SECOND 50u          /* ticks */
#define NO_PICTURE SECOND   /* for two pictures */
#define NO_FIRST_MAP 10u    /* the first map also waits for the next picture to begin */
#define NO_NEXT_MAP 5u      /* 100 ms; the slowest movie has a picture every 42 ms */
#define MAPS_SURE 100u      /* so many good maps, 4 s, and the faults before them are forgotten */
#define NONE SCOPES_MAPS
/* CANON_LIVE_PATH: how Canon has opened the live view */
#define PATH_TWO_PICTURES 2u /* and 3: two outputs at the same time, and this path never connects the unit; 4: closed */
#define PATH_CLOSED 4u

#ifdef R5_VIDEO_MENU
/* In "scope", beside the diagram (waveform_driver.h) */
#define FINDER(scope) ((scope) / SCOPES_ON_FINDER & 1u)
#define CHANGES_AT 3u /* the first bit of the number of changes */
#endif

/* The other core sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

CODE static void go(uint32_t state)
{
    S.state = state;
    S.since = 0u;
}

/* The next state waits for new pictures from now on */
CODE static void go_and_wait(uint32_t state)
{
    S.wait = S.pictures;
    go(state);
}

CODE static uint32_t two_pictures_passed(void)
{
    return S.pictures - S.wait >= 2u;
}

CODE static void stop(void)
{
    waveform_stop();
    waveform_layer_hide();
}

/* A stop that did not reach the unit: once more at each tick. Who waits for two pictures begins anew, because until now the unit could write. */
CODE static void stop_again(void)
{
    if (!S.to_stop)
        return;
    waveform_stop();
    S.wait = S.pictures;
}

/* A fault. The unit goes off, and retry() takes it over again after a pause. When Canon has closed the unit meanwhile, that is the
 * reason and no fault: the next tick sees it. */
CODE static void lose(uint32_t why)
{
    if (!waveform_ours())
        return;
    if (S.state == SCOPES_COUNTING)
        stop();
    S.why = why;
    S.trouble = SCOPES_FAULTY;
    ++S.tries;
    go(SCOPES_LOST);
}

/* 2, 5 and then 10 seconds, without an end: nothing here is lost until power off */
CODE static void retry(void)
{
    if (S.since < (S.tries <= 1u ? 2u : S.tries == 2u ? 5u : 10u) * SECOND)
        return;
    S.why = SCOPES_FINE;
    go_and_wait(SCOPES_SETTLING);
}

/* Two pictures without Canon waiting for the unit and with its input closed: Canon's own first setting has passed. Earlier the
 * picture would never be complete, and the live view would freeze. */
CODE static void settle(const struct waveform_live *live)
{
    if (live->joined || live->input)
        S.wait = S.pictures;
    if (two_pictures_passed()) {
        if (waveform_leave())
            go_and_wait(SCOPES_LEAVING);
        else
            lose(SCOPES_OTHER_PARAMETERS);
    } else if (S.since > NO_PICTURE) {
        lose(SCOPES_NO_SETTING);
    }
}

CODE static void take_over(const struct waveform_live *live)
{
    if (live->joined || live->input) {
        lose(SCOPES_JOINED_AGAIN);
    } else if (two_pictures_passed()) {
        if (waveform_report())
            go(SCOPES_READY);
    } else if (S.since > NO_PICTURE) {
        lose(SCOPES_NO_PICTURES);
    }
}

CODE static void begin(uint32_t scope, const struct waveform_live *live)
{
    /* The diagram may have been hidden for hours since the unit became ours. When Canon uses it again, wait until it is free. */
    if (live->joined || live->input) {
        go_and_wait(SCOPES_SETTLING);
        return;
    }
    if (!live->right) {
        lose(SCOPES_NO_RIGHT);
        return;
    }
    if (!scopes_plan_make(SCOPES_DIAGRAM(scope), live->width, live->height, &S.plan)) {
        lose(SCOPES_SIZE);
        return;
    }
#ifdef R5_VIDEO_MENU
    scopes_look(&S.plan, SCOPES_DIAGRAM(scope), FINDER(scope));
#endif
    S.scope = scope;
    S.width = live->width;
    S.height = live->height;
    if (!waveform_set_up())
        return;
    /* Begin behind the map that was shown last. So that one is not written even if it is still on the screen, because Canon did not
     * hide the layer. */
    S.writing = SCOPES_LAST;
    if (!waveform_write_next()) { /* the last call: from here on the unit writes into memory */
        lose(SCOPES_NO_RIGHT);
        return;
    }
    S.finishing = NONE;
    S.maps = S.quiet = 0u;
    S.seen = S.done;
    S.wait = S.seen + 2u; /* the first picture may have begun before the address */
    go(SCOPES_COUNTING);
}

/* 1: the unit has finished nothing for too long */
CODE static uint32_t stands_still(uint32_t now)
{
    S.quiet = now == S.seen ? S.quiet + 1u : 0u;
    S.seen = now;
    return S.quiet >= (S.maps ? NO_NEXT_MAP : NO_FIRST_MAP);
}

#ifdef R5_VIDEO_MENU
/* The scale and the levels of Canon's zebra, as the rows of the menu say. The kind of the picture is asked once, so that both stand for the same one */
CODE static void draw_lines(volatile uint32_t *map)
{
    const uint32_t diagram = SCOPES_DIAGRAM(S.scope), vector = diagram == SCOPES_VECTORSCOPE, signal = scopes_look_signal(scopes_signal());
    const uint32_t scale = video_setting_is(vector ? VIDEO_SET_VECTOR_SCALE : VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON);
    if (!vector && video_setting_is(VIDEO_SET_WAVEFORM_LINES, VIDEO_LINES_ZEBRA)) {
        uint32_t percent[2];
        scopes_zebra(percent);
        scopes_lines_zebra(&S.plan, signal, percent, scale, map);
    } else if (scale) {
        scopes_lines_draw(&S.plan, diagram, signal, map);
    }
}
#endif

/* A map that the unit has finished: what the processor adds to it, and then the display gets it */
CODE static void show(uint32_t map)
{
#ifdef R5_VIDEO_MENU
    /* SCOPES_LAST is never the map that the unit writes now (waveform_write_next). While nothing is shown it is of another diagram, so nothing fades from it */
    scopes_trace_run(scopes_api.map(map), S.shown ? scopes_api.map(SCOPES_LAST) : 0, video_setting_used(VIDEO_SET_TRACE_ATTACK),
                     video_setting_used(VIDEO_SET_TRACE_PERSISTENCE), SCOPES_CELL_LINE(&S.plan));
    draw_lines(scopes_api.map(map)); /* its last picture has ended, and nobody sees it yet */
#else
    scopes_lines_draw(&S.plan, SCOPES_DIAGRAM(S.scope), scopes_signal(), scopes_api.map(map)); /* the same */
#endif
#ifdef R5_QUICK_ROW
    scopes_look_place(&S.plan, SCOPES_DIAGRAM(S.scope)); /* a finger can have moved it since the last map */
#endif
    BARRIER();
    if (waveform_layer_show(map))
        lose(SCOPES_NO_LAYER);
}

/* The unit counts: show the finished map, and give the unit the next one. Scope 0: the diagram has to go away.
 *
 * live->input says nothing here, because our own address has opened the input. There is no question for live->joined either. Canon
 * joins the unit only by the word that waveform_leave() has set to 0. If it waited all the same, the maps have to go on: a unit that
 * stops while Canon waits for it holds up the live view. */
CODE static void next_map(uint32_t scope, const struct waveform_live *live)
{
    if (!live->right) {
        lose(SCOPES_NO_RIGHT);
        return;
    }
    if (scope != S.scope || live->width != S.width || live->height != S.height) {
        stop();
        go_and_wait(SCOPES_STOPPING);
        return;
    }
    const uint32_t now = S.done; /* once: the interrupt counts on */
    if (stands_still(now)) {
        lose(SCOPES_NO_MAP);
        return;
    }
    if ((int32_t)(now - S.wait) < 0) /* as a difference, so it holds when the count runs over */
        return;
    if (S.finishing == NONE) {
        /* The picture at work still goes into the old map, so that one is finished one end later */
        const uint32_t at_work = S.writing;
        if (!waveform_write_next()) {
            lose(SCOPES_NO_RIGHT);
            return;
        }
        S.finishing = at_work;
        S.wait = S.done + 1u; /* read after the call */
        return;
    }
    const uint32_t map = S.finishing;
    S.finishing = NONE;
    if (++S.maps >= MAPS_SURE)
        S.tries = 0u;
    show(map);
}

/* 1: the unit is closed, or Canon has closed it and opened it again since the last tick. Nothing of the old opening counts then. */
CODE static uint32_t opening_ended(const struct waveform_live *live)
{
    BARRIER(); /* as in waveform_ours() */
    const uint32_t opening = waveform_last_opening();
    if (live->open && opening == S.opening)
        return 0u;
    S.opening = opening;
    S.to_stop = 0u; /* the new opening has no address of ours */
    if (S.state != SCOPES_CLOSED) {
        waveform_layer_hide();
        S.why = SCOPES_FINE;
        S.tries = S.left = 0u;
        go(SCOPES_CLOSED);
    }
    return 1u;
}

/* The picture is there and the diagram should be, but Canon has not opened the unit: after a second the menu says so. A live view that
 * has just begun, or a unit that is open, begins anew. */
CODE static void watch_closed(uint32_t scope, const struct waveform_live *live)
{
    S.closed = scope && !live->open ? S.closed + 1u : 0u;
#ifdef R5_VIDEO_MENU
    S.expected = scope && S.closed < SECOND; /* for canon_histogram.c */
#endif
    if (S.closed < SECOND)
        return;
    S.closed = SECOND;
    const uint32_t path = scopes_api.read(CANON_LIVE_PATH);
    S.trouble = path >= PATH_TWO_PICTURES && path < PATH_CLOSED ? SCOPES_WIDE : SCOPES_FAULTY;
}

/* Copies a row and returns 1 when it was another one */
CODE static uint32_t row_copy(uint32_t *to, const uint32_t *from)
{
    uint32_t changed = 0u;
    for (uint32_t i = 0u; i < SCOPES_LOG_WORDS; ++i) {
        changed |= to[i] != from[i];
        ((volatile uint32_t *)to)[i] = from[i]; /* volatile: the image has no memcpy */
    }
    return changed;
}

/* Not 0: the row has a reason why there is no diagram, .why or .refused */
CODE static uint32_t row_has_reason(const uint32_t *words)
{
    return words[1] | words[2];
}

/* What has changed since the last tick goes into the row that waits. A reason stays in it until it is written, also when the fault is
 * over by then; only another reason takes its place. */
CODE static void log_note(void)
{
    const uint32_t answered = __atomic_load_n(&scopes_opening.answered, __ATOMIC_ACQUIRE);
#ifdef R5_SINGLE_PASS
    const uint32_t counted = P.here || P.open ? P.result << 8 | P.open << 16 : 0u; /* a part can be held in another movie mode too */
    const uint32_t words[SCOPES_LOG_WORDS] = {S.state | counted,
                                              P.here ? P.why : S.why,
                                              P.here ? P.place : scopes_opening.refused,
                                              P.here ? P.found : scopes_opening.value,
                                              answered,
                                              waveform_last_opening(),
                                              S.elsewhere != 0u,
                                              S.longest};
#else
    const uint32_t words[SCOPES_LOG_WORDS] = {S.state, S.why, scopes_opening.refused, scopes_opening.value, answered, waveform_last_opening(),
                                              S.elsewhere != 0u, S.longest};
#endif
    BARRIER();
    if (scopes_opening.asked != answered || waveform_last_opening() != S.opening)
        return; /* the hook is at work on the other core, or a new live view has begun since opening_ended(): the words may not belong together,
                 * and the next tick looks again */
    if (!row_copy(S.seen_row, words))
        return;
    if (row_has_reason(words) || !S.row_waits || !row_has_reason(S.row))
        (void)row_copy(S.row, words);
    S.row_waits = 1u;
}

/* One row at a change, and once a second at most */
CODE static void log_changes(void)
{
    log_note();
    if (S.log_wait) {
        --S.log_wait;
        return;
    }
    if (!S.row_waits)
        return;
    S.log_wait = SECOND;
    scopes_api.log(S.row);
    S.row_waits = row_copy(S.row, S.seen_row); /* what is true now comes after the reason */
}

/* The diagram that belongs over the picture, SCOPES_WAVEFORM ..., or 0. And may the unit be opened with the next live view? */
CODE static uint32_t scope_now(uint32_t view)
{
    scopes_opening.wanted = view & SCOPES_MAY_OPEN;
    BARRIER(); /* Canon's display task on the other core reads it. The hook asks for the choice itself. */
    const uint32_t scope = view & SCOPES_VISIBLE ? video_choice() & VIDEO_SCOPE : 0u;
#ifdef R5_COUNTED
    if (counted_state.kind) /* a diagram of the processor still has the maps and the layer. It gives them back in this tick (counted.c) */
        return 0u;
#endif
#ifdef R5_VIDEO_MENU
    return scope ? scope | (view & SCOPES_ON_FINDER) | video_settings_state.changes << CHANGES_AT : 0u;
#else
    return scope;
#endif
}

#ifdef R5_SINGLE_PASS
/* A map that is on neither display, as in waveform_write_next() */
CODE static uint32_t free_map(void)
{
    uint32_t map = (S.writing + 1u) % SCOPES_MAPS;
    while (map == S.last[0] || map == S.last[1])
        map = (map + 1u) % SCOPES_MAPS;
    return map;
}

/* Another diagram, or none: the old one goes away before the plan of the new one says where it stands */
CODE static void small_plan(uint32_t scope)
{
    waveform_layer_hide();
    S.scope = scope;
    if (!scope)
        return;
    (void)scopes_plan_make(SCOPES_DIAGRAM(scope), SCOPES_SPOT_COLUMNS, SCOPES_SPOT_LINES, &S.plan); /* the places and colours are those of this size */
    scopes_look(&S.plan, SCOPES_DIAGRAM(scope), FINDER(scope));
}

/* A reader of the camera that has not answered for a long time: nothing is retried then, and the menu says what helps. In a live view with one output the
 * diagram does without it, so there the sentence would be wrong */
CODE static void held_note(uint32_t path)
{
    if (P.held >= SINGLE_PASS_HELD_LONG && path >= PATH_TWO_PICTURES) {
        if (P.here)
            S.trouble = SCOPES_HELD;
    } else if (S.trouble == SCOPES_HELD) {
        S.trouble = path < PATH_TWO_PICTURES ? SCOPES_NOTHING : SCOPES_FAULTY; /* until the next diagram */
    }
}

/* 1: a diagram of the processor has the maps and the layer (counted.c). Nothing of them may be touched then */
CODE static uint32_t processor_has_maps(void)
{
#ifdef R5_COUNTED
    return counted_state.kind != 0u;
#else
    return 0u;
#endif
}

/* With two outputs of the live view Canon never opens its unit. Then the diagram comes from counts of a small live picture, one now and one then.
 * 1: so it is now, and all of this tick is done. The step also runs when it is not so: it gives back what a count may still hold. On a firmware on which
 * Canon's numbers for it are not known, nothing of this happens, and these modes have no diagram, as in an image without the option. */
CODE static uint32_t small_picture(uint32_t scope, const struct waveform_live *live)
{
    if (!single_pass_is_known())
        return 0u;
    const uint32_t path = scopes_api.read(CANON_LIVE_PATH), here = !live->open && path == PATH_TWO_PICTURES && !processor_has_maps();
    const uint32_t recording = scopes_api.read(CANON_RECORDING_STATE), begins = here && !P.here;
    const uint32_t fresh = begins || scope != S.scope || recording != S.wait;
    if (here)
        (void)opening_ended(live);
    if (!here) {
        if (P.here)
            waveform_layer_hide();
        P.here = 0u;
        (void)single_pass_diagram_step(0u, 1u, &S.plan, 0);
        held_note(path);
        return 0u;
    }
    P.here = 1u;
    S.wait = recording; /* nobody else needs this word while the unit is closed */
    if (begins) {
        single_pass_diagram_begin();
        S.trouble = SCOPES_NOTHING; /* that of the live view before */
        S.closed = 0u;
    }
    if (begins || scope != S.scope)
        small_plan(scope);
    const uint32_t map = free_map(), news = single_pass_diagram_step(scope, fresh, &S.plan, scopes_api.map(map));
    if (news == SINGLE_PASS_MAP) {
        S.writing = map;
        const uint32_t took = single_pass_diagram_longest();
        S.longest = took > S.longest ? took : S.longest;
        show(map);
    } else if (news == SINGLE_PASS_LATE) {
        waveform_layer_hide();
        S.trouble = SCOPES_FAULTY;
    }
    held_note(path);
    S.expected = scope && !S.trouble; /* for canon_histogram.c */
    log_changes();
    return 1u;
}
#endif

CODE void scopes_step(void)
{
    if (!scopes_api.active())
        return; /* the boot checks refused the mod */
    const uint32_t view = scopes_view(), scope = scope_now(view);
    struct waveform_live live;
    waveform_look(&live);
#ifdef R5_SINGLE_PASS
    if (small_picture(scope, &live))
        return;
#endif
    watch_closed(scope, &live);
    const uint32_t ended = opening_ended(&live);
    log_changes(); /* after it, so that a row never has the fault of the live view before */
    if (ended)
        return;
    stop_again();
    if (!(view & SCOPES_VISIBLE) && S.state != SCOPES_COUNTING && S.state != SCOPES_STOPPING) {
        S.wait = S.pictures; /* nothing new now: later two new pictures are waited for */
        return;
    }
    ++S.since;
    switch (S.state) {
    case SCOPES_CLOSED: /* Canon has opened the unit since the last tick */
        go_and_wait(SCOPES_SETTLING);
        break;
    case SCOPES_SETTLING:
        settle(&live);
        break;
    case SCOPES_LEAVING:
        take_over(&live);
        break;
    case SCOPES_READY:
        if (scope) /* without one the unit stays as it is: open, but out of Canon's way */
            begin(scope, &live);
        break;
    case SCOPES_COUNTING:
        next_map(scope, &live);
        break;
    case SCOPES_STOPPING:
        if (two_pictures_passed())
            go(SCOPES_READY);
        else if (S.since > NO_PICTURE)
            lose(SCOPES_NO_PICTURES);
        break;
    default:
        retry();
        break;
    }
}
