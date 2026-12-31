/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware by itself: decides, and waveform_layer_driver.c shows the diagram.
 * Diagrams that the processor makes (counted.h): which one belongs over the picture, and a part of its next map in each tick.
 *
 * Maps and layer are those of the waveform unit. scopes.c gives them up when such a diagram is chosen, and gets them back when counted_state.kind is 0. A
 * map is shown when its last line is written, and is written again only when it is off the screen. Nothing here waits: what is not there now is asked
 * for again at the next tick, without an end.
 *
 * In playback (--playback-scopes) that is each diagram, also those that the waveform unit makes over the live picture: Canon has it closed there. */
#include "counted.h"
#include "counted_picture.h"
#include "video_menu.h"
#include "video_settings.h"
#include "waveform_driver.h"
#ifdef OBSERVER_FIRMWARE
#include "observer.h"
#include "observer-source.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct counted_state counted_state;
#define S counted_state
/* Ticks, 20 ms each */
#define QUIET 5u         /* so long at least after the stop of the waveform unit, for the layer to go too */
#define MISSES_MOST 25u  /* half a second without new numbers or without a picture, and an old diagram goes */
#define PAUSE 250u       /* 5 s after a refusal */
#define PAUSE_FOR_IMAGE 10u /* the next image can be coded in another way */
#define ROWS_AT_ONCE 32u /* of a map: four ticks for a whole one */
#define NOT_SHOWN 0xFFFFFFFFu /* as counted_state.place: no place, so the map goes to the layer again */
#define KIND COUNTED_KIND
#define DETAIL COUNTED_DETAIL
#if defined(R5_CIE) || defined(R5_PLAYBACK)
#define MEASURES 1 /* some diagrams are counted from the points of the picture (counted_measure.c) */
#endif
/* The other core and the display see what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

#ifdef OBSERVER_FIRMWARE
static const char row[] DATA = "R5CD K=%u W=%u V=%X";
CODE static void native_log(uint32_t kind, uint32_t why, uint32_t value)
{
    observer_api.debug(OBSERVER_CLASS, OBSERVER_LEVEL, row, kind, why, value);
}
const struct counted_api counted_api DATA = {native_log};
#endif

/* A row at each change */
CODE static void say(uint32_t kind, uint32_t why)
{
    const uint32_t now = kind << 8 | why;
    if (now != S.said)
        counted_api.log(kind, why, scopes_api.read(CANON_HISTOGRAM_COUNT));
    S.said = now;
}

/* The kind of diagram that is chosen, if the processor makes it here, and COUNTED_DETAIL */
CODE static uint32_t kind_now(uint32_t playback)
{
#ifdef R5_HISTOGRAM
    if (video_setting_is(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_HISTOGRAM))
        return COUNTED_HISTOGRAM | (counted_histogram_rgb() ? DETAIL : 0u);
#endif
#ifdef R5_CIE
    if (video_setting_is(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_CIE))
        return COUNTED_CIE | (video_setting_is(VIDEO_SET_VECTOR_SCALE, VIDEO_ON) ? DETAIL : 0u);
#endif
    return playback && (video_choice() & VIDEO_SCOPE) ? COUNTED_OF_UNIT : COUNTED_NONE;
}

/* What the display in use should show, or 0. The number of changes is in it when a setting makes another diagram; the CIE diagram over the live picture
 * is not measured again for them, because they change its place and look only */
CODE static uint32_t choice_now(void)
{
    uint32_t view = scopes_view(), playback = 0u;
#ifdef R5_PLAYBACK
    const uint32_t image = playback_view();
    if (image) {
        view = image;
        playback = COUNTED_PLAYBACK;
    }
#endif
    const uint32_t kind = view & SCOPES_VISIBLE ? kind_now(playback) : (uint32_t)COUNTED_NONE;
    if (!kind)
        return COUNTED_NONE;
    const uint32_t anew = playback || (kind & KIND) == COUNTED_HISTOGRAM ? video_settings_state.changes << COUNTED_CHANGES_AT : 0u;
    return kind | (view & SCOPES_ON_FINDER) | playback | anew;
}

/* The diagram leaves the screen, and scopes.c may have the maps */
CODE static void end(void)
{
    if (S.kind)
        waveform_layer_hide();
    S.kind = COUNTED_NONE;
    S.row = 0u;
#ifdef MEASURES
    counted_measure_reset();
#endif
}

/* Two bytes in Canon's list of rights: may this display read the memory window of the maps? */
CODE static uint32_t display_reads(uint32_t finder)
{
    const uint32_t rights = scopes_api.read(finder ? CANON_FINDER_MEMORY_RIGHT : CANON_REAR_MEMORY_RIGHT);
    return (rights >> (finder ? 24u : 8u) & 0xFFu) == 1u;
}

/* The unit has an address, or the picture for which it had one is still at work. That one ends with the second new picture after the stop (waveform_stop),
 * however long that takes, or when Canon closes the unit: for good, also when it is opened again before two pictures have passed. In SCOPES_STOPPING
 * scopes.c has noted the picture at the stop. After a fault it waits for nothing, so the count begins here, and a stop can have missed the unit */
CODE static uint32_t unit_writes(void)
{
    if (scopes_state.state == SCOPES_COUNTING || scopes_state.to_stop) {
        S.quiet = 0u;
        return 1u;
    }
    if (scopes_state.state == SCOPES_STOPPING) {
        S.quiet = 1u;
        S.stopped = scopes_state.wait;
        return 1u;
    }
    if (scopes_state.state == SCOPES_CLOSED) /* for a tick at least, also when it is open again */
        S.stopped = scopes_state.pictures - 2u;
    else if (!S.quiet)
        S.stopped = scopes_state.pictures;
    S.quiet += S.quiet < QUIET;
    return S.quiet < QUIET || scopes_state.pictures - S.stopped < 2u;
}

/* The finished map goes to the display. 1: Canon has refused it */
CODE static uint32_t show(void)
{
#ifdef R5_QUICK_ROW
    scopes_look_place(&scopes_state.plan, SCOPES_DIAGRAM(scopes_state.scope)); /* a finger can have moved it since the last map */
#endif
    BARRIER();
    return waveform_layer_show(S.map);
}

#ifdef R5_HISTOGRAM
/* Never a map that was shown last on one of the two displays: it can still be on the screen */
CODE static void next_map(void)
{
    do {
        S.map = (S.map + 1u) % SCOPES_MAPS;
    } while (S.map == scopes_state.last[0] || S.map == scopes_state.last[1]);
}

/* New numbers for the next map */
CODE static uint32_t take(void)
{
    const uint32_t why = counted_histogram_take((S.choice & DETAIL) != 0u);
    if (why != COUNTED_FINE)
        return why;
    if (!S.kind) { /* the maps and the layer are needed from now on */
        counted_histogram_plan((S.choice & DETAIL) != 0u, (S.choice & SCOPES_ON_FINDER) != 0u);
        scopes_state.scope = SCOPES_WAVEFORM; /* the diagram whose window it has, for its place and for a finger that moves it */
        S.kind = COUNTED_HISTOGRAM;
    }
    next_map();
    return COUNTED_FINE;
}

/* One tick at the histogram: some lines of the map at work */
CODE static uint32_t histogram(void)
{
    const uint32_t why = S.row ? (uint32_t)COUNTED_FINE : take();
    if (why)
        return why;
    volatile uint32_t *const map = scopes_api.map(S.map);
    const uint32_t scale = video_setting_is(VIDEO_SET_WAVEFORM_SCALE, VIDEO_ON);
    for (uint32_t i = 0u; i < ROWS_AT_ONCE; ++i, ++S.row)
        counted_histogram_line(S.row, scale, map + COUNTED_WORDS * S.row);
    if (S.row < COUNTED_ROWS)
        return COUNTED_FINE;
    S.row = 0u;
    return show() ? COUNTED_NO_LAYER : COUNTED_FINE;
}
#endif

#ifdef MEASURES
CODE static uint32_t place(void)
{
#ifdef R5_QUICK_ROW
    return video_place(1u); /* a finger moves the CIE diagram with the vectorscope */
#else
    return 0u;
#endif
}

/* waveform_layer_show() shows nothing, and calls that no fault, when Canon has just gone to the other display. So its note of the last map says here
 * whether this one is there; if not, the next tick tries again */
CODE static uint32_t show_new(uint32_t finder)
{
    const uint32_t before = scopes_state.last[finder];
    scopes_state.last[finder] = SCOPES_MAPS;
    const uint32_t refused = show();
    if (scopes_state.last[finder] != S.map) {
        scopes_state.last[finder] = before;
        S.place = NOT_SHOWN;
    }
    return refused;
}

/* The words for the layer, and whose window it is, for its place and for a finger that moves it */
CODE static void plan(uint32_t finder)
{
#ifdef R5_CIE
    if ((S.choice & KIND) == COUNTED_CIE) {
        counted_cie_plan(finder);
        scopes_state.scope = SCOPES_VECTORSCOPE;
    }
#endif
#ifdef R5_PLAYBACK
#ifdef R5_HISTOGRAM
    if ((S.choice & KIND) == COUNTED_HISTOGRAM) {
        counted_histogram_plan((S.choice & DETAIL) != 0u, finder);
        scopes_state.scope = SCOPES_WAVEFORM;
    }
#endif
    if ((S.choice & KIND) == COUNTED_OF_UNIT)
        counted_unit_plan(finder);
#endif
}

/* The finished map stays the same. It goes to the layer once, and again when a setting or a finger has changed the look, or Canon has not shown it */
CODE static uint32_t stand(uint32_t finder)
{
    const uint32_t changes = video_settings_state.changes, at = place();
    if (scopes_state.shown && changes == S.look && at == S.place)
        return COUNTED_FINE;
    if (changes != S.look) {
        waveform_layer_hide(); /* colours and opacity go to a hidden layer only */
        plan(finder);
    }
    S.look = changes;
    S.place = at;
    return show_new(finder) ? COUNTED_NO_LAYER : COUNTED_FINE;
}

/* One tick at a diagram from the points of the picture: a portion of a measurement, or nothing */
CODE static uint32_t measured(void)
{
    const uint32_t finder = (S.choice & SCOPES_ON_FINDER) != 0u;
    if (!S.kind) {
        plan(finder);
        S.look = video_settings_state.changes;
        S.kind = S.choice & KIND;
    }
    const uint32_t why = counted_measure_step(S.choice, scopes_state.last[finder]);
    if (why == COUNTED_READY) {
        S.map = counted_measure_state.map;
        S.row = COUNTED_ROWS;
        S.place = NOT_SHOWN;
        BARRIER();
    } else if (why == COUNTED_OTHER) { /* never over a picture to which it does not belong */
        waveform_layer_hide();
        S.row = 0u;
    } else if (why) {
        return why;
    }
    return S.row ? stand(finder) : COUNTED_FINE;
}
#endif

/* Over the live picture Canon counts for the histogram */
#define LIVE_HISTOGRAM ((S.choice & (KIND | COUNTED_PLAYBACK)) == COUNTED_HISTOGRAM)

/* One tick at the diagram that is chosen. Returns why there is none, COUNTED_FINE also for a part that is done */
CODE static uint32_t work(void)
{
    uint32_t why = COUNTED_FINE;
#ifdef R5_HISTOGRAM
    if (LIVE_HISTOGRAM)
        why = histogram();
#endif
#ifdef MEASURES
    if (!LIVE_HISTOGRAM)
        why = measured();
#endif
    if (why == COUNTED_NO_NUMBERS || why == COUNTED_OLD || why == COUNTED_NO_PICTURE) { /* what is on the screen stays for a moment: Canon can be writing */
        if (S.misses == MISSES_MOST)
            return why;
        ++S.misses;
        return COUNTED_FINE;
    }
    S.misses = 0u;
    if (why) {
        S.pause = why == COUNTED_CODING && (S.choice & COUNTED_PLAYBACK) ? PAUSE_FOR_IMAGE : PAUSE;
        S.refused = why;
    }
    return why;
}

/* Why the diagram cannot be there now, before anything is written */
CODE static uint32_t hindrance(uint32_t writes)
{
    if (writes)
        return COUNTED_BUSY;
    if (!display_reads((S.choice & SCOPES_ON_FINDER) != 0u))
        return COUNTED_NO_RIGHT;
    return S.pause ? S.refused : (uint32_t)COUNTED_FINE;
}

CODE void counted_step(void)
{
    if (!scopes_api.active())
        return; /* the boot checks refused the mod */
    const uint32_t choice = choice_now(), writes = unit_writes();
    if (choice != S.choice) { /* another diagram, display or setting: at once, also after a refusal */
        end();
        S.choice = choice;
        S.pause = S.misses = 0u;
    }
    if (!choice) {
        say(COUNTED_NONE, COUNTED_FINE);
        return;
    }
    S.pause -= S.pause != 0u;
    uint32_t why = hindrance(writes);
    if (!why)
        why = work();
    if (why)
        end();
    scopes_state.expected = !why && !(choice & COUNTED_PLAYBACK); /* for canon_histogram.c, as scopes.c says it of its own */
    if (why || scopes_state.shown) /* not at each new try */
        say(choice & KIND, why);
}
