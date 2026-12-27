/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The panel with the settings as a row of the quick row (video_panel.h): the quick row opens and closes it, gives it keys and fingers, and makes the
 * changes. The way through the pages is the worker's. Canon's GUI task sees one word of it, so it never draws half a step. */
#include "quick_row.h"
#include "video_panel.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct video_panel_state video_panel_state;
#define S video_panel_state
#define NOTE_TICKS 100u /* a grey row says for two seconds why */
#define MIDDLE 512u     /* of the rear screen, in the steps of a place that a finger gave a diagram */
_Static_assert(!(QUICK_HINT & VIDEO_PANEL_WORD) && !(LOOK_COUNTED & (QUICK_HINT | VIDEO_PANEL_WORD)), "the dialog is the row, the hint or the panel");
_Static_assert(VIDEO_PANEL_ITEMS <= QUICK_ITEMS && VIDEO_PANEL_RESOURCE_BYTES <= QUICK_RESOURCE_BYTES, "it is drawn in the room of the quick row");

CODE static uint32_t diagram_is_vector(void)
{
    return VIDEO_KIND_LIKE_VECTOR(video_setting_chosen(VIDEO_SET_SCOPE_KIND));
}

CODE static uint32_t diagram_is_on(uint32_t display)
{
    return video_setting_chosen(VIDEO_SET_SCOPE_REAR + display) == VIDEO_ON;
}

/* 1: the diagram stands in the left half. In the viewfinder it always stands at its side */
CODE static uint32_t diagram_is_left(uint32_t display)
{
    const uint32_t vector = diagram_is_vector(), place = display ? 0u : video_place(vector);
    if (place)
        return VIDEO_PLACE_X(place) < MIDDLE;
    return video_setting_chosen(vector ? VIDEO_SET_VECTOR_SIDE : VIDEO_SET_WAVEFORM_SIDE) != 0u;
}

/* Can the diagram lie under it? By the settings, so the panel is not made anew while a diagram moves */
CODE static uint32_t lies_under(uint32_t display)
{
    const uint32_t vector = diagram_is_vector();
    if (display)
        return 1u;
    return diagram_is_on(display) && (video_setting_chosen(vector ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) != VIDEO_NORMAL || video_place(vector) ||
                                      diagram_is_left(display) != S.right);
}

CODE static void write_word(uint32_t display)
{
    struct video_panel_view v;
    video_panel_fit(&S.way);
    v.page = S.way.page;
    v.list = S.way.list;
    v.first = S.way.first;
    v.focus = S.way.focus;
    v.note = S.way.note;
    v.right = S.right;
    v.solid = lies_under(display);
    S.word = video_panel_word(&v);
}

CODE void video_panel_open(uint32_t display)
{
    video_panel_begin(&S.way);
    S.right = diagram_is_on(display) && diagram_is_left(display); /* beside the diagram, and there it stays, so no line goes away from under a finger */
    S.ticks = 0u;
    write_word(display);
}

CODE void video_panel_step(uint32_t display)
{
    S.ticks = S.way.note ? S.ticks + 1u : 0u;
    if (S.ticks >= NOTE_TICKS)
        S.way.note = 0u;
    write_word(display);
}

CODE uint32_t video_panel_key(uint32_t key)
{
    S.ticks = 0u;
    if (key == QUICK_KEY_SET)
        return video_panel_press(&S.way);
    video_panel_move(&S.way, key == QUICK_KEY_RIGHT);
    return VIDEO_PANEL_GOES_ON;
}

CODE static void view_of(uint32_t word, struct video_panel_view *v)
{
    video_panel_from_word(word, v);
    v->finder = v->number = 0u;
}

CODE uint32_t video_panel_finger(uint32_t x, uint32_t y)
{
    struct video_panel_view v;
    view_of(S.word, &v);
    S.ticks = 0u;
    return video_panel_tap(&S.way, video_panel_at(&v, x - video_panel_x(&v), y - video_panel_y(&v))); /* before it: a large number, so nothing */
}

CODE uint32_t video_panel_box(uint32_t word)
{
    struct video_panel_view v;
    view_of(word, &v);
    return QUICK_BOX(video_panel_x(&v), video_panel_y(&v), VIDEO_PANEL_WIDTH, video_panel_height(&v));
}

CODE uint32_t video_panel_draw(const uint32_t view[LIVE_VIEW_WORDS], struct live_dialog_item *out)
{
    struct video_panel_view v;
    video_panel_from_word(view[1], &v);
    v.finder = view[0];
    v.number = view[2];
    return video_panel_items(&v, &S.words, out);
}
