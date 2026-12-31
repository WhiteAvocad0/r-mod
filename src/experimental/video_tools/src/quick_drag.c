/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The diagram follows a finger on the rear screen while the button Place of the quick row says Free (quick_row.h). Worker task.
 *
 * quick_touch.c says where the finger came down and where it is now. This file turns that into a place for the diagram, and scopes_look.c keeps it
 * inside the picture. A new place counts from the next map on, so nothing begins anew and Canon gets no call more. When Canon loses the release of
 * a finger, the diagram stays where it is: it moves only when the finger does, and the next contact ends this one. */
#include "quick_row.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct quick_drag_state quick_drag_state;
#define S quick_drag_state
#define PLAN scopes_state.plan
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define PAUSE 5u  /* ticks between two places: ten in a second */
#define NO_TAP 8  /* steps of 720 x 480 that a finger must go before the diagram does */
/* From the points of the rear screen, 1024 x 682, to a quarter of the 720 x 480 steps in which Canon counts a finger, and back; times 65536 */
#define ACROSS 11520u
#define DOWN 11531u
#define POINTS_ACROSS 93207
#define POINTS_DOWN 93116
#define ONE 65536u

CODE static uint32_t vectorscope(void)
{
    return (scopes_state.scope & VIDEO_SCOPE) == SCOPES_VECTORSCOPE;
}

/* The steps that the diagram on the rear screen covers at least in part */
CODE uint32_t quick_drag_diagram(void)
{
    if (!scopes_state.shown || PLAN.layer[0])
        return 0u;
    uint32_t size[2];
    scopes_look_size(&PLAN, size);
    const uint32_t x = PLAN.layer[8] * ACROSS / ONE, y = PLAN.layer[9] * DOWN / ONE;
    const uint32_t end_x = ((PLAN.layer[8] + size[0]) * ACROSS + ONE - 1u) / ONE, end_y = ((PLAN.layer[9] + size[1]) * DOWN + ONE - 1u) / ONE;
    return x | y << 8 | (end_x - x) << 16 | (end_y - y) << 24; /* QUICK_BOX, whose numbers are quarters too */
}

/* 1: a diagram that has more than one place is on the rear screen */
CODE static uint32_t is_there(void)
{
    return quick_drag_diagram() && video_setting_used(vectorscope() ? VIDEO_SET_VECTOR_SIZE : VIDEO_SET_WAVEFORM_SIZE) != VIDEO_FULLSCREEN;
}

CODE uint32_t quick_drag_box(void)
{
    return is_there() ? quick_drag_diagram() : 0u;
}

CODE uint32_t quick_drag_moved(uint32_t contact)
{
    return contact != S.contact || S.moved;
}

CODE static uint32_t begin(uint32_t contact)
{
    if (QUICK_CONTACT_AREA(contact) != QUICK_AT_DIAGRAM || !is_there())
        return 0u;
    uint32_t size[2];
    scopes_look_size(&PLAN, size);
    S.vector = vectorscope();
    S.x = (int32_t)(PLAN.layer[8] + size[0] / 2u);
    S.y = (int32_t)(PLAN.layer[9] + size[1] / 2u);
    S.pause = 0u;
    return 1u;
}

CODE static uint32_t beyond(int32_t way)
{
    return way > NO_TAP || way < -NO_TAP;
}

/* The way of the finger since it came down is the way of the diagram. The last place counts at once */
CODE static void follow(uint32_t point)
{
    const int32_t x = (int32_t)QUICK_CONTACT_X(point) - (int32_t)QUICK_CONTACT_X(S.contact);
    const int32_t y = (int32_t)QUICK_CONTACT_Y(point) - (int32_t)QUICK_CONTACT_Y(S.contact);
    S.moved |= beyond(x) || beyond(y);
    if (S.pause && (point & QUICK_FINGER_DOWN)) {
        --S.pause;
        return;
    }
    if (!S.moved)
        return;
    S.pause = PAUSE - 1u;
    quick_row_put(S.vector, scopes_look_free(&PLAN, S.x + ((x * POINTS_ACROSS + 0x8000) >> 16), S.y + ((y * POINTS_DOWN + 0x8000) >> 16)));
}

CODE void quick_drag_step(uint32_t free)
{
    const uint32_t contact = quick_touch_state.contact;
    BARRIER(); /* in this order: the hook writes the point first */
    const uint32_t point = quick_touch_state.point;
    if (contact != S.contact) {
        S.contact = contact;
        S.moved = 0u; /* also of one that moves nothing: it can be a tap */
        S.held = free && begin(contact);
    }
    if (!S.held)
        return;
    if (!free || !is_there() || vectorscope() != S.vector) { /* locked, or another diagram: the finger has nothing in its hand any more */
        S.held = 0u;
        return;
    }
    if (QUICK_CONTACT_NUMBER(point) != QUICK_CONTACT_NUMBER(contact))
        return; /* a new contact has just begun, and the next tick sees it whole */
    follow(point);
    S.held = point >> 31;
}
