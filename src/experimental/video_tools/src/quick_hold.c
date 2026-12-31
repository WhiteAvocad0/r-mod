/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * A key of Canon's as the button of the quick row (quick_row.h): held for a second it opens and closes the row, pressed shortly it does what it always does.
 *
 * The depth-of-field button has a level that can be read, so Canon keeps it (quick_keys.c). Another key comes as two events, pressed and let go, and
 * Canon would act on the first one. So the hook for the events of the GUI (quick_touch.c) keeps the press, and at the release it is known what it was:
 *
 *   short   the hook calls Canon's function for events with the press, and then the release goes on as always. So Canon's function comes at the release
 *   long    the worker has opened or closed the row, and Canon gets neither of the two
 *
 * Whose press it is gets decided once, when the key goes down, and holds until it is let go, whatever has opened meanwhile. Canon gets a press only when
 * at the release all is as it was at the press: the live picture of a movie, the same button chosen, no clip begun or ended. Nothing is sent through
 * Canon's list of events, so nothing of ours can get lost there or come too late. When a release gets lost, the next press begins anew.
 *
 * The press goes through the hook once more, so with the row in the viewfinder open a short SET is a key of the row (quick_keys.c). */
#include "quick_row.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_hold_state quick_hold_state;
#define S quick_hold_state
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define LONG 50u   /* ticks: one second, as for the depth-of-field button */
#define RECORDS 3u /* CANON_RECORDING_STATE while a clip runs; 0 without one, else it begins or ends */
#define WAITS 1u   /* lowest bit of "press": it is not known yet whether it is long or short. Above it stands the number of the press */
#define KIND 3u    /* bits of the third word of an event: 0 a new press, 1 a repeat, 2 a long one */
enum { NOBODY, CANONS, OURS }; /* of "owner" */

/* The press that Canon gets back, as its own events are */
static const uint32_t presses[QUICK_HOLD_KEYS][4] DATA = {{0u, QUICK_CODE_SET, 0u, 1u}, {0u, QUICK_CODE_MAGNIFY, 0u, 1u}};

/* Hook and worker: 1 for the one of them that decides about this press. It is one step, so never both */
CODE static uint32_t decide(uint32_t press)
{
    return (press & WAITS) && __atomic_compare_exchange_n(&S.press, &press, press & ~WAITS, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
}

/* ---- the hook, on the task that hands out Canon's events ---- */

/* 1: this key is the button now, over the live picture of a movie. While Canon empties its list of events it drops every key, so that is not our time */
CODE static uint32_t is_button(uint32_t code, uint32_t recording)
{
    const uint32_t display = quick_row_api.read(CANON_GUI_DISPLAY);
    return S.code == code && (!recording || recording == RECORDS) && quick_row_api.read(CANON_GUI_QUEUE) == quick_row_api.read(CANON_GUI_QUEUE + 8u) &&
           display <= 1u && live_dialog_picture(display);
}

CODE static uint32_t owner_of_press(uint32_t code)
{
    const uint32_t recording = quick_row_api.read(CANON_RECORDING_STATE);
    if (!is_button(code, recording))
        return CANONS;
    S.key = code;
    S.recording = recording;
    S.began = quick_touch_state.ticks;
    BARRIER(); /* the worker sees these three first */
    S.press = (S.press | WAITS) + 2u;
    return OURS;
}

/* 1: Canon must not get this release */
CODE static uint32_t take_release(uint32_t at)
{
    const uint32_t owner = S.owner[at], code = presses[at][1], recording = quick_row_api.read(CANON_RECORDING_STATE);
    S.owner[at] = NOBODY;
    if (owner != OURS)
        return 0u;
    if (S.key != code || !decide(S.press)) /* another button was chosen and pressed meanwhile; or it was long */
        return 1u;
    if (recording != S.recording || !is_button(code, recording))
        return 1u;
    quick_row_api.handle(presses[at]);
    return 0u;
}

/* The number of a release is that of its press + 1 */
CODE uint32_t quick_hold_take(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1], press = code & ~1u, at = press == QUICK_CODE_MAGNIFY;
    if (press != presses[at][1] || slot == presses[at]) /* no such key; or the press that Canon gets back */
        return 0u;
    if (code & 1u)
        return take_release(at);
    if (!(slot[2] & KIND))
        S.owner[at] = owner_of_press(code);
    return S.owner[at] == OURS;
}

/* ---- the worker ---- */

CODE uint32_t quick_hold_step(uint32_t code)
{
    S.code = code;
    const uint32_t press = S.press;
    BARRIER(); /* what belongs to it is not older */
    /* Something of Canon's has come over the picture, another button was chosen, or a clip begins or ends: then it means nothing any more */
    const uint32_t over = S.key != code || S.recording != quick_row_api.read(CANON_RECORDING_STATE);
    return (over || quick_touch_state.ticks - S.began >= LONG) && decide(press) && !over;
}
