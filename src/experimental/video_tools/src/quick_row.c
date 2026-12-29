/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * When the quick row is there, and what its buttons do (quick_row.h). */
#include "quick_row.h"
#ifdef R5_CIE
#include "counted.h"
#include "counted_picture.h"
#endif
#include "scopes.h"
#include "video_page.h"
#include "video_panel.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#include "observer.h"
#include "observer-source.h"
#include "root_native.h"
#endif
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_row_state quick_row_state;
#define S quick_row_state
#define V video_settings_state
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define FINDER 1u
/* Ticks */
#define AWAY 25u       /* half a second in a menu or on another display closes the row; an eye may leave the viewfinder for a moment */
#define LATE_MOST 25u  /* for a tap that ends while Canon draws new words */
#define IDLE 400u      /* viewfinder, and the panel: 8 s without an input */
#define RECORDS 3u     /* CANON_RECORDING_STATE while a clip runs; 0 without one, else it begins or ends */

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
static const char row[] DATA = "R5QR B=%u L=%X C=%X";
CODE static void native_log(uint32_t button, uint32_t look, uint32_t contact)
{
    observer_api.debug(OBSERVER_CLASS, OBSERVER_LEVEL, row, button, look, contact);
}
const struct quick_row_api quick_row_api DATA = {
    native_read, root_mod_active, native_log, (void (*)(uint32_t, uint32_t, uint32_t, uint32_t))CANON_GUI_POST_EVENT,
    (void (*)(const uint32_t *))(CANON_HOOK_GUI_EVENT + 1u), /* its first instructions are the hook, which knows this event */
};
#endif

/* ---- what is wanted: worker, and asked again on Canon's GUI task ---- */

/* The live picture of a movie is on this display, and nothing of Canon's over it */
CODE static uint32_t usable(uint32_t display)
{
    return display <= FINDER && live_dialog_picture(display) && scopes_state.hindered != SCOPES_PHOTOS && !scopes_clean_page();
}

/* Can the diagram lie under the open row? On the rear screen a larger one reaches down to it, and one that a finger has moved can stand anywhere. In
 * the viewfinder only Fullscreen does. By the settings, not by the place, so the row is not made anew while a diagram moves or begins again. */
CODE static uint32_t lies_under(uint32_t display, uint32_t vector, uint32_t size)
{
    return display == FINDER ? size == VIDEO_FULLSCREEN : size != VIDEO_NORMAL || video_place(vector);
}

/* What the row shows of the diagram that is chosen */
CODE static uint32_t look_of_diagram(uint32_t display)
{
    const uint32_t vector = VIDEO_KIND_LIKE_VECTOR(video_setting_chosen(VIDEO_SET_SCOPE_KIND));
    const uint32_t size = video_setting_chosen(vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE);
    uint32_t look = size << LOOK_SIZE_AT | video_setting_chosen(vector ? VIDEO_SET_VECTOR_GAIN : VIDEO_SET_WAVEFORM_GAIN) << LOOK_GAIN_AT;
    look |= size == VIDEO_FULLSCREEN ? LOOK_FULL : 0u;
    look |= vector ? LOOK_VECTOR : 0u;
    look |= video_setting_chosen(vector ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE) ? LOOK_LEFT : 0u;
    look |= video_setting_chosen(VIDEO_SET_SCOPE_REAR + display) == VIDEO_ON ? LOOK_ON : 0u;
    return look | ((look & LOOK_ON) && lies_under(display, vector, size) ? LOOK_SOLID : 0u);
}

/* The settings as the row shows them, but for the number of a line */
CODE static uint32_t look_now(uint32_t display, uint32_t open)
{
    uint32_t look = open | look_of_diagram(display) | video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE) << LOOK_TYPE_AT;
    look |= S.free ? LOOK_FREE : 0u;
    look |= video_setting_chosen(VIDEO_SET_VECTOR_SCALE) == VIDEO_ON ? LOOK_LINES : 0u;
    look |= video_setting_chosen(VIDEO_SET_VECTOR_TYPE) == VIDEO_VECTOR_SPOT ? LOOK_SPOT : 0u;
    look |= video_setting_chosen(VIDEO_SET_MARKERS) >> display & 1u ? LOOK_MARKS : 0u;
    look |= quick_row_api.read(CANON_RECORDING_STATE) ? LOOK_CLIP : 0u;
#ifdef R5_HISTOGRAM
    look |= video_setting_chosen(VIDEO_SET_SCOPE_KIND) == VIDEO_KIND_HISTOGRAM ? LOOK_HISTOGRAM : 0u;
#endif
#ifdef R5_CIE
    look |= video_setting_chosen(VIDEO_SET_SCOPE_KIND) == VIDEO_KIND_CIE ? LOOK_CIE : 0u;
    /* Not at each try that is refused, as every five seconds with HLG: only when a picture is counted, or while the last diagram waits for the next one */
    if ((look & LOOK_CIE) && (look & LOOK_ON) && counted_state.kind == COUNTED_CIE) {
        const uint32_t says = counted_measure_says();
        look |= says == COUNTED_STANDS ? LOOK_MEASURED : says == COUNTED_WORKS || counted_state.row ? LOOK_MEASURING : 0u;
    }
#endif
    return display == FINDER ? look | (S.focus + 1u) << LOOK_FOCUS_AT : look;
}
_Static_assert(VIDEO_SET_SCOPE_FINDER == VIDEO_SET_SCOPE_REAR + FINDER, "the switch of each display");

CODE static uint32_t wanted(uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t display = quick_row_api.read(CANON_GUI_DISPLAY), open = S.row;
    view[0] = display;
    view[1] = view[2] = view[3] = 0u;
    if (!usable(display) || (open && S.display != display))
        return 0u;
    if (!open && display == FINDER) { /* no symbol there: nobody can touch it */
        view[1] = QUICK_HINT | video_setting_chosen(VIDEO_SET_QUICK_BUTTON);
        return quick_hint_state.on;
    }
    if (open == QUICK_PANEL) {
        view[1] = video_panel_state.word;
        view[2] = quick_line_number();
        view[3] = V.count + V.read; /* another value stands in a line: chosen, or from the file */
        return 1u;
    }
    view[1] = open ? look_now(display, open) : 0u; /* the symbol alone looks the same for all settings */
    view[2] = open == QUICK_LINE_NUMBER ? quick_line_number() : 0u;
    return 1u;
}

/* ---- on Canon's GUI task ---- */
CODE static uint32_t write_row(const uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t look = view[1];
    const uint32_t count = look & VIDEO_PANEL_WORD ? video_panel_draw(view, S.items) :
                           look & QUICK_HINT       ? quick_hint_items(look & ~QUICK_HINT, S.items) :
                                                     quick_row_items(view[0], look, view[2], S.items);
    return live_dialog_write(CANON_DIALOGS, S.items, count, S.resource, sizeof S.resource);
}
CODE static void apply(uint32_t time, uint32_t request);
CODE static uint32_t event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument);
CODE static void cancelled(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_cancelled(&S.live, request);
}
static const struct live_dialog_owner owner DATA = {LIVE_QUICK_ROW, S.resource, wanted, write_row, apply, cancelled, event};
CODE static void apply(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_apply(&S.live, &owner, request);
}
CODE static uint32_t event(uint32_t dialog, uint32_t context, uint32_t number, uint32_t value, uint32_t argument)
{
    (void)context;
    (void)value;
    if (dialog && dialog == S.live.dialog && quick_keys_dial(number))
        return 0u;
    return live_dialog_event(&S.live, &owner, dialog, number, argument);
}
CODE uint32_t quick_row_wants_keys(void)
{
    return S.row && !S.closing && S.live.dialog && S.live.drawn[0] == FINDER && usable(FINDER);
}

/* ---- on the worker: a button ---- */

/* As in the menu, but from this task. Canon's GUI task writes the same words while a page of the menu is open, and never at another time. So each side
 * says first what it does and then looks at the other one, as for the values of the file (video_settings_file.c). A page that opens at this very moment
 * wins: then the button does nothing. */
CODE static uint32_t may_change(void)
{
    V.moving = 1u;
    BARRIER();
    return !video_page_busy();
}
CODE static void changed(void)
{
    BARRIER();
    V.moving = 0u;
}
CODE static void choose(uint32_t setting, uint32_t value)
{
    if (may_change())
        video_setting_choose(setting, value);
    changed();
}
CODE void quick_row_put(uint32_t vector, uint32_t place)
{
    if (may_change())
        video_place_choose(vector, place);
    changed();
}
CODE void quick_row_put_size(uint32_t setting, uint32_t size)
{
    choose(setting, size);
}
CODE void quick_row_put_line(uint32_t part)
{
    if (may_change())
        video_line_choose(part);
    changed();
}

/* The place at which the focus begins in a row */
CODE static uint32_t first_focus(uint32_t open)
{
#ifdef VIDEO_COUNTED_KINDS /* the row of the vectorscope has them in the viewfinder, one behind the other */
    const uint32_t kind = video_setting_chosen(VIDEO_SET_SCOPE_KIND);
    if (kind > VIDEO_KIND_VECTOR && (open == QUICK_FIRST || open == QUICK_VECTOR))
        return open == QUICK_FIRST ? 2u : QUICK_HISTOGRAM_PLACE + kind - VIDEO_KIND_VECTOR - 1u;
#endif
    if (open == QUICK_WAVEFORM)
        return 1u + video_setting_chosen(VIDEO_SET_WAVEFORM_TYPE);
    if (open == QUICK_VECTOR)
        return 1u + video_setting_chosen(VIDEO_SET_VECTOR_TYPE);
    if (open == QUICK_LINE_NUMBER)
        return 2u; /* Up 1: beside the number, which SET would put in the middle */
    return open == QUICK_FIRST && video_setting_chosen(VIDEO_SET_SCOPE_KIND) == VIDEO_KIND_VECTOR ? 2u : 1u;
}

CODE static void go_to(uint32_t open)
{
    S.focus = first_focus(open);
    S.idle = 0u; /* a row on the rear screen does not count, so this can be the number of the last one */
    BARRIER(); /* wanted() on the other task: the place before the row */
    S.row = open;
}

#ifdef VIDEO_COUNTED_KINDS
/* A diagram of the processor (counted.h): it has no row of its own. Both or none, as below. The CIE diagram is measured again when it is there already */
CODE static void press_kind(uint32_t kind, uint32_t there)
{
#ifdef R5_CIE
    if (there && kind == VIDEO_KIND_CIE)
        counted_measure_again();
#else
    (void)there;
#endif
    if (may_change()) {
        video_setting_choose(VIDEO_SET_SCOPE_KIND, kind);
        video_setting_choose(VIDEO_SET_SCOPE_REAR + S.display, VIDEO_ON);
    }
    changed();
}
#endif

/* A diagram: switches it on, and when it is on already, its own row opens */
CODE static void press_diagram(uint32_t look, uint32_t vector)
{
    if ((look & LOOK_ON) && LOOK_OF_BUTTON(look) && !(look & LOOK_VECTOR_ROW) == !vector) {
        go_to(vector ? QUICK_VECTOR : QUICK_WAVEFORM);
        return;
    }
    if (may_change()) { /* both or none: else the other diagram would be chosen and stay off */
        video_setting_choose(VIDEO_SET_SCOPE_KIND, vector ? VIDEO_KIND_VECTOR : 0u);
        video_setting_choose(VIDEO_SET_SCOPE_REAR + S.display, VIDEO_ON);
    }
    changed();
}

/* The next size or gain, and after the last one that can be chosen the first */
CODE static void press_next(uint32_t setting, uint32_t now)
{
    choose(setting, now + 1u < video_setting_values(setting) ? now + 1u : 0u);
}

/* A button that only changes how the diagram looks. The types stand in the row in the order of their setting */
CODE static void press_look(uint32_t button, uint32_t look)
{
    const uint32_t vector = look & LOOK_VECTOR;
    switch (button) {
    case QUICK_SIDE: choose(vector ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE, !(look & LOOK_LEFT)); break;
    case QUICK_SIZE: press_next(vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE, look >> LOOK_SIZE_AT & 3u); break;
    case QUICK_GAIN: press_next(vector ? VIDEO_SET_VECTOR_GAIN : VIDEO_SET_WAVEFORM_GAIN, look >> LOOK_GAIN_AT & 3u); break;
    case QUICK_LINES: choose(VIDEO_SET_VECTOR_SCALE, look & LOOK_LINES ? VIDEO_OFF : VIDEO_ON); break;
    case QUICK_NORMAL:
    case QUICK_SPOT:
        choose(VIDEO_SET_VECTOR_TYPE, button - QUICK_NORMAL);
#ifdef VIDEO_COUNTED_KINDS
        choose(VIDEO_SET_SCOPE_KIND, VIDEO_KIND_VECTOR); /* in the viewfinder: in place of the diagram that stands in this row too */
#endif
        break;
    default: choose(VIDEO_SET_WAVEFORM_TYPE, button - QUICK_LINE); break;
    }
}

CODE static void press(uint32_t button, uint32_t look)
{
    switch (button) {
    case QUICK_OFF: choose(VIDEO_SET_SCOPE_REAR + S.display, VIDEO_OFF); break; /* which diagram it was stays chosen */
    case QUICK_WAVE:
    case QUICK_VECT: press_diagram(look, button == QUICK_VECT); break;
    case QUICK_MARKS: /* on this display, as the diagram */
        if (may_change())
            video_marks_switch(S.display);
        changed();
        break;
    case QUICK_LOCK: S.free = !S.free; break;
    case QUICK_BACK: go_to(S.row == QUICK_LINE_NUMBER ? QUICK_WAVEFORM : QUICK_FIRST); break;
    case QUICK_ONE_LINE:
        if ((look >> LOOK_TYPE_AT & 7u) == VIDEO_TYPE_ONE_LINE) /* on already: its own row opens, as that of a diagram */
            go_to(QUICK_LINE_NUMBER);
        else
            press_look(button, look);
        break;
    case QUICK_MENU:
        if (look & LOOK_CLIP) {
            S.free = 0u;
            video_panel_open(S.display);
            go_to(QUICK_PANEL);
        } else {
            quick_menu_press();
            S.closing = 1u;
        }
        break;
#ifdef R5_HISTOGRAM
    case QUICK_HISTOGRAM: press_kind(VIDEO_KIND_HISTOGRAM, 0u); break;
#endif
#ifdef R5_CIE
    case QUICK_CIE: press_kind(VIDEO_KIND_CIE, (look & LOOK_ON) && (look & LOOK_CIE)); break;
#endif
    default:
        if (button >= QUICK_UP_10)
            quick_line_press(button);
        else
            press_look(button, look);
        break;
    }
}

/* What a key or a finger on the panel comes to */
CODE static void panel_does(uint32_t what)
{
    const struct video_panel_way *way = &video_panel_state.way;
    const uint32_t recording = quick_row_api.read(CANON_RECORDING_STATE);
    if (recording && recording != RECORDS && what != VIDEO_PANEL_CLOSES) /* nothing is changed in the moment in which a clip begins or ends */
        return;
    switch (what) {
    case VIDEO_PANEL_CHOOSES: choose(way->setting, way->value); break;
    case VIDEO_PANEL_RESETS:
        quick_row_put(0u, 0u);
        quick_row_put(1u, 0u);
        break;
    case VIDEO_PANEL_OPENS_LINE: go_to(QUICK_LINE_NUMBER); break;
    case VIDEO_PANEL_CLOSES: S.closing = 1u; break;
    default: break;
    }
}

/* Presses what stands in this place, if the picture of the row is that of the settings now */
CODE static void press_place(uint32_t place, uint32_t look, uint32_t contact)
{
    const uint32_t button = quick_row_button(look, place);
    quick_row_api.log(button, look, contact);
    if (button != QUICK_NONE)
        press(button, look);
}

/* ---- on the worker: the finger ---- */

/* 1: the dialog on the screen is the one that is wanted now, so a button means what is written on it. LOOK_WORDS may differ: a measurement ends at any
 * moment, also under a finger */
CODE static uint32_t drawn_now(uint32_t view[LIVE_VIEW_WORDS])
{
    const uint32_t served = S.live.served;
    BARRIER(); /* no request is open, so nobody writes "drawn" */
    if (S.live.posted != served || !S.live.dialog || !wanted(view))
        return 0u;
    const uint32_t words = view[1] & VIDEO_PANEL_WORD ? 0u : LOOK_WORDS; /* the panel has other things in these bits */
    return view[0] == S.live.drawn[0] && !((view[1] ^ S.live.drawn[1]) & ~words) && view[2] == S.live.drawn[2] && view[3] == S.live.drawn[3];
}

/* Of so many places, those in the lower line */
CODE static uint32_t in_line(uint32_t places)
{
    return places < QUICK_LINE_PLACES ? places : QUICK_LINE_PLACES;
}

/* 1 + the place of the open row at which this contact is, 0: none */
CODE static uint32_t place_at(uint32_t contact)
{
    const uint32_t area = QUICK_CONTACT_AREA(contact), places = quick_row_places(S.row), lower = in_line(places), upper = area == QUICK_AT_UPPER;
    const uint32_t from = upper ? lower : 0u, to = upper ? places : lower, x = QUICK_CONTACT_X(contact);
    if (area != QUICK_AT_ROW && !upper) /* on the panel, or on the diagram: quick_tap() */
        return 0u;
    for (uint32_t place = from, left = QUICK_RIGHT - (to - from) * QUICK_WIDTH; place < to; ++place, left += QUICK_WIDTH)
        if (x - left < QUICK_WIDTH) /* left of it: a large number */
            return place + 1u;
    return 0u;
}

/* A finger that was down before this picture of the row meant another one. Only the number of the line, a value or a mark in the same lines of the panel,
 * and LOOK_WORDS leave all buttons as they are. Returns 1 for a picture with other buttons. */
CODE static uint32_t look_at_picture(void)
{
    if (S.live.posted != S.live.served) /* Canon's task writes "drawn" now */
        return 0u;
    BARRIER();
    const uint32_t drawn = S.live.drawn[1], panel = drawn & VIDEO_PANEL_WORD, number = (drawn & LOOK_ROW) == QUICK_LINE_NUMBER;
    const uint32_t look = panel ? drawn & ~VIDEO_PANEL_MARKS : number ? QUICK_LINE_NUMBER : drawn, other = look ^ S.made_look;
    if (S.made == S.live.made)
        return 0u;
    const uint32_t changed = S.unseen || (panel || number ? other : other & ~LOOK_WORDS); /* nobody saw a button before the first picture */
    S.unseen = 0u;
    if (changed)
        S.old = quick_touch_state.contact;
    S.made = S.live.made;
    S.made_look = look;
    return changed;
}

/* 1: Canon draws the row anew, and all buttons stay what they are. Also when it has taken the old picture away and the next one is not asked for yet, as
 * after a request that came too late: the measurement had ended meanwhile */
CODE static uint32_t new_words(uint32_t view[LIVE_VIEW_WORDS])
{
    if ((S.live.posted == S.live.served && S.live.dialog) || !S.row || S.unseen || !wanted(view) || view[0])
        return 0u;
    return !((view[1] ^ S.made_look) & ~LOOK_WORDS);
}

/* Such a drawing begins by itself, so a tap that ends during it waits for the picture, half a second at most. Returns the tap for this tick. "S.late" is
 * the one that waits; a newer one takes its place */
CODE static uint32_t tap_in_time(uint32_t contact)
{
    uint32_t view[LIVE_VIEW_WORDS];
    if (contact)
        S.late_ticks = 0u;
    else
        contact = S.late;
    S.late = 0u;
    if (S.closing) /* a row that closes chooses nothing more */
        return 0u;
    const uint32_t area = QUICK_CONTACT_AREA(contact);
    if (!contact || area == QUICK_AT_PANEL || area == QUICK_AT_DIAGRAM || !new_words(view))
        return contact;
#ifdef R5_CIE
    /* It has come before the diagram was complete, so it does not ask for the next one */
    const uint32_t place = place_at(contact);
    if ((view[1] & LOOK_MEASURING) && place && quick_row_button(view[1], place - 1u) == QUICK_CIE)
        return 0u;
#endif
    if (++S.late_ticks <= LATE_MOST)
        S.late = contact;
    return 0u;
}

CODE static void finger_on_panel(uint32_t contact)
{
    S.idle = 0u;
    if (!S.closing)
        panel_does(video_panel_finger(QUICK_CONTACT_X(contact), QUICK_CONTACT_Y(contact)));
}

CODE static void finger(uint32_t contact)
{
    uint32_t view[LIVE_VIEW_WORDS];
    contact = tap_in_time(contact);
    const uint32_t now = drawn_now(view); /* first this: then no picture comes between the two looks */
    const uint32_t changed = look_at_picture();
    if (!contact || contact == S.old || !now || view[0] || changed) /* a tap that is over at the first look at other buttons meant none of them */
        return;
    if (QUICK_CONTACT_AREA(contact) == QUICK_AT_SYMBOL) {
        S.display = 0u;
        go_to(S.row ? QUICK_CLOSED : QUICK_FIRST);
        return;
    }
    if (QUICK_CONTACT_AREA(contact) == QUICK_AT_PANEL) {
        finger_on_panel(contact);
        return;
    }
    const uint32_t place = place_at(contact);
    if (place && !quick_line_was_held(contact)) /* an empty place does nothing either */
        press_place(place - 1u, view[1], contact);
}

CODE static uint32_t line_box(uint32_t places, uint32_t top)
{
    return places ? QUICK_BOX(QUICK_RIGHT - places * QUICK_WIDTH, top, places * QUICK_WIDTH, QUICK_HEIGHT) : 0u;
}

/* 1: Canon is about to make the wanted dialog. 0 after a refusal, until the next try is on its way */
CODE static uint32_t comes(void)
{
    return S.live.posted != S.live.served || (!S.live.refused && S.live.why <= LIVE_NOT_WANTED);
}

/* Where fingers are ours: on the row that is on the screen and on the one that is about to come, so none that is meant for a button moves Canon's AF
 * point. While Canon makes no dialog nobody sees a button, and all fingers are Canon's */
CODE static void write_boxes(void)
{
    uint32_t view[LIVE_VIEW_WORDS], symbol = 0u, places = 0u, panel = 0u;
    if (comes() && wanted(view) && !view[0]) {
        if (view[1] & VIDEO_PANEL_WORD)
            panel = video_panel_box(view[1]);
        else
            symbol = 1u;
        places = quick_row_places(S.row);
    }
    if (S.live.dialog && !S.live.drawn[0]) {
        const uint32_t look = S.live.drawn[1], box = look & VIDEO_PANEL_WORD ? video_panel_box(look) : 0u, drawn = box ? 0u : quick_row_places(look & LOOK_ROW);
        symbol |= !box;
        places = drawn > places ? drawn : places;
        panel = box > panel ? box : panel; /* the height is in the highest bits */
    }
    quick_touch_state.box[QUICK_AT_PANEL] = panel;
    const uint32_t lower = in_line(places);
    quick_touch_state.box[QUICK_AT_SYMBOL] = symbol ? QUICK_BOX(QUICK_SYMBOL_LEFT, QUICK_SYMBOL_TOP, QUICK_WIDTH, QUICK_SYMBOL_HEIGHT) : 0u;
    quick_touch_state.box[QUICK_AT_ROW] = line_box(lower, QUICK_TOP);
    quick_touch_state.box[QUICK_AT_UPPER] = line_box(places - lower, QUICK_UPPER_TOP);
    /* Beside the open panel every touch is Canon's */
    const uint32_t tap = quick_tap_box(S.row != QUICK_PANEL && !quick_row_api.read(CANON_GUI_DISPLAY) && usable(0u)), drag = S.free && places ? quick_drag_box() : 0u;
    quick_touch_state.box[QUICK_AT_DIAGRAM] = drag ? drag : tap; /* a free diagram that is away for a moment: a tap still knows where it was */
}

/* ---- on the worker: the keys of the viewfinder ---- */

/* The focus goes to the next place that has a button, and around at the ends */
CODE static void move(uint32_t right)
{
    const uint32_t look = look_now(S.display, S.row), places = quick_row_places(look);
    uint32_t to = S.focus;
    for (uint32_t i = 0u; i < places; ++i) {
        to = right ? (to + 1u < places ? to + 1u : 0u) : (to ? to : places) - 1u;
        if (quick_row_button(look, to) != QUICK_NONE)
            break;
    }
    S.focus = to;
}

CODE static void keys(uint32_t there)
{
    for (uint32_t key; (key = quick_keys_next(S.row == QUICK_PANEL)) != QUICK_KEY_NONE;) {
        /* Accepted: when the release of a held SET gets lost, a tap right after it counts as that release, once */
        const uint32_t was_held = key == QUICK_KEY_SET && quick_line_was_held(QUICK_BY_KEY);
        S.idle = 0u;
        if (!there || S.closing || key == QUICK_KEY_PART) /* a row that closes chooses nothing more */
            continue;
        if (S.row == QUICK_PANEL)
            panel_does(video_panel_key(key));
        else if (key != QUICK_KEY_SET)
            move(key == QUICK_KEY_RIGHT);
        else if (!was_held)
            press_place(S.focus, look_now(S.display, S.row), 0u);
    }
}

/* ---- on the worker: a button that is held ---- */

/* 1 + the place that a finger or SET holds down in the row of Select Line, 0: none */
CODE static uint32_t held_place(uint32_t by)
{
    if (by == QUICK_BY_KEY)
        return quick_keys_set_down() ? S.focus + 1u : 0u;
    BARRIER(); /* a point with the number of this contact is not older than it */
    const uint32_t point = quick_touch_state.point, area = by & 7u << 29, place = place_at(by);
    if (!(point & QUICK_FINGER_DOWN) || QUICK_CONTACT_NUMBER(point) != QUICK_CONTACT_NUMBER(by) || by == S.old)
        return 0u;
    return place == place_at((point & ~(7u << 29)) | area) && QUICK_CONTACT_Y(point) - QUICK_TOP < QUICK_HEIGHT ? place : 0u;
}

/* The next step waits until the last one is on the screen, so a finger or SET never runs ahead of the number. At the first and the last line it moves
 * nothing any more, and then the row can close by itself: the release of SET may be lost. */
CODE static void hold(uint32_t there)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t by = S.display == FINDER ? QUICK_BY_KEY : quick_touch_state.contact;
    const uint32_t place = there && S.row == QUICK_LINE_NUMBER && !S.closing ? held_place(by) : 0u;
    if (!quick_line_hold(place, by) || !drawn_now(view))
        return;
    const uint32_t button = quick_row_button(S.row, place - 1u);
    if (button < QUICK_UP_10 || button == QUICK_MIDDLE)
        return;
    const uint32_t line = video_line();
    quick_line_again(button);
    if (video_line() != line)
        S.idle = 0u;
}

/* ---- on the worker: opening and closing ---- */

/* The button, on the display in use */
CODE static void toggle(uint32_t display)
{
    if (S.row) {
        S.closing = 1u;
        return;
    }
    if (!usable(display))
        return;
    quick_keys_begin();
    (void)quick_line_was_held(QUICK_BY_KEY); /* a SET that was held when the row closed */
    S.idle = 0u;
    S.display = display;
    go_to(QUICK_FIRST);
    if (display == FINDER) /* who has found the button needs no hint any more */
        choose(VIDEO_SET_QUICK_HINT, VIDEO_OFF);
}

/* The button that was chosen in the menu, held for a second. In the row for the line a held SET goes on by itself, so there it stays a key of the row, in the
 * viewfinder, where keys choose */
CODE static uint32_t button_long(uint32_t display)
{
    static const uint8_t codes[] DATA = {[VIDEO_BUTTON_DOF] = 0u, [VIDEO_BUTTON_SET] = QUICK_CODE_SET, [VIDEO_BUTTON_MAGNIFY] = QUICK_CODE_MAGNIFY};
    const uint32_t code = codes[video_setting_chosen(VIDEO_SET_QUICK_BUTTON)];
    const uint32_t line = code == QUICK_CODE_SET && S.row == QUICK_LINE_NUMBER && S.display == FINDER;
    const uint32_t level = quick_button_long(), key = quick_hold_step(!line && usable(display) ? code : 0u);
    return code ? key : level;
}

CODE static uint32_t full(void)
{
    const uint32_t vector = VIDEO_KIND_LIKE_VECTOR(video_setting_chosen(VIDEO_SET_SCOPE_KIND));
    return video_setting_chosen(vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) == VIDEO_FULLSCREEN;
}

CODE void quick_row_step(void)
{
    if (!quick_row_api.active())
        return; /* the boot checks refused the mod, and no finger is ours */
    const uint32_t display = quick_row_api.read(CANON_GUI_DISPLAY), contact = quick_touch_tap();
    const uint32_t there = S.row && display == S.display && usable(display);
    S.away = !S.row || there ? 0u : S.away + 1u;
    if (S.away >= AWAY)
        S.closing = 1u;
    S.unseen = S.unseen || !there; /* until the next picture: look_at_picture() */
    if (button_long(display))
        toggle(display);
    if (S.row && S.display == FINDER)
        keys(there);
    if (S.row && (S.display == FINDER || S.row == QUICK_PANEL) && ++S.idle >= IDLE)
        S.closing = 1u;
    finger(contact);
    hold(there);
    if (S.row == QUICK_PANEL)
        video_panel_step(S.display);
    if (S.closing) {
        S.row = QUICK_CLOSED;
        S.closing = 0u;
    }
    S.free = S.free && S.row && !full(); /* locked again when the row closes, and Fullscreen has one place */
    quick_drag_step(S.free);
    if (contact && QUICK_CONTACT_AREA(contact) == QUICK_AT_DIAGRAM) /* after the step, which says whether this contact has moved the diagram */
        quick_tap(contact);
    quick_menu_step();
    quick_hint_step(display == FINDER && !S.row && usable(FINDER) && !quick_row_api.read(CANON_RECORDING_STATE));
    write_boxes(); /* before the request for the dialog */
    live_dialog_step(&S.live, &owner);
}
