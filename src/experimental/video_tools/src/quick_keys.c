/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The keys of the quick row (quick_row.h).
 *
 * SET and the joystick come from the hook for Canon's events (quick_touch.c), before Canon sees them; the dials come to the dialog of the row. Both only
 * put them into a list, each its own because they are two tasks of Canon's, and the worker does the work. What is ours, Canon does not get.
 *
 * Whose press it is gets decided once, at its first event, and holds until it is let go, also when the row has closed or something of Canon's has come
 * over it. A push of the joystick is one press, however many directions it goes through. With a full list a new press goes to Canon, so the camera is
 * never without its keys, whatever our worker does. A release can get lost: then the next SET, or the joystick pressed in, begins anew. A direction can
 * belong to the same push still, so it begins anew only when Canon has emptied its list of events since, which is how it loses keys. Accepted: when the
 * release of the pressed joystick gets lost without that, the next direction counts as SET, once.
 *
 * The depth-of-field button is only looked at; Canon does with it what it always does. */
#include "quick_row.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_keys_state quick_keys_state;
#define S quick_keys_state
/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

/* ---- Canon's numbers ---- */
/* Events of class 0, as the hook sees them */
#define SET_PRESSED QUICK_CODE_SET
#define SET_FREE (QUICK_CODE_SET + 1u)
#define STICK_FREE 118u    /* once after every push, whatever it was */
#define STICK_FIRST 119u   /* eight directions: up, up right, up left, right, left, down right, down left, down. A held one repeats */
#define STICK_PRESSED 127u /* only from the middle, so it is always a new push */
#define KIND 3u            /* bits of the third word: 0 a new one, 1 a repeat, 2 a long one */
#define RECORDS 3u /* CANON_RECORDING_STATE while a clip runs; 0 without one, else it begins or ends */

enum { NOBODY, CANONS, OURS };                       /* of "owner" */
enum { PUSH_OVER, PUSH_NEW, PUSH_MOVED, PUSH_PRESSED }; /* of "push". OVER: nothing of it counts any more */
#define BEGINS 0x100u    /* in the list: the first event of a push */
#define EVENT_OF_DIAL 0xFFFFu /* in the list of the dials: the event */
#define KEYS_BEFORE 16u  /* in the list of the dials, above the event: how many keys had come before it, so that the worker keeps the order */
#define FOR_RELEASES 2u  /* places that no press and no direction takes: one for the release of each key */

/* ---- the lists ---- */

/* 1: it is in the list. "keep": so many places have to stay free */
CODE static uint32_t put(struct quick_key_list *list, uint32_t event, uint32_t keep)
{
    const uint32_t at = list->put;
    if (at - list->got >= QUICK_LIST - keep)
        return 0u;
    list->events[at % QUICK_LIST] = event;
    BARRIER(); /* the event before its number */
    list->put = at + 1u;
    return 1u;
}

/* The caller has seen that there is one, and nobody else takes any out */
CODE static uint32_t take_out(struct quick_key_list *list)
{
    const uint32_t at = list->got;
    const uint32_t event = list->events[at % QUICK_LIST];
    BARRIER(); /* read before the place is free again */
    list->got = at + 1u;
    return event;
}

/* The row wants a new press now */
CODE static uint32_t wanted(void)
{
    const uint32_t recording = quick_row_api.read(CANON_RECORDING_STATE);
    return (!recording || recording == RECORDS) && quick_row_wants_keys();
}

/* ---- the hook, on the task that hands out Canon's events ---- */

CODE uint32_t quick_keys_take(const volatile uint32_t *slot)
{
    const uint32_t code = slot[1], is_new = !(slot[2] & KIND), set = code == SET_PRESSED || code == SET_FREE;
    if (!set && code - STICK_FREE > STICK_PRESSED - STICK_FREE)
        return 0u;
    uint32_t *const owner = &S.owner[set];
    if (code == SET_FREE || code == STICK_FREE) {
        const uint32_t ours = *owner == OURS;
        *owner = NOBODY;
        if (ours)
            (void)put(&S.keys, code, 0u); /* it has its place, unless the row has closed and nobody empties the list */
        return ours;
    }
    const uint32_t emptied = quick_row_api.read(CANON_GUI_QUEUE);
    if (is_new && (code == SET_PRESSED || code == STICK_PRESSED || *owner == NOBODY || (*owner == OURS && emptied != S.emptied))) {
        if (!set)
            S.emptied = emptied;
        *owner = wanted() && put(&S.keys, code | BEGINS, FOR_RELEASES) ? OURS : CANONS;
    } else if (*owner == NOBODY) {
        *owner = CANONS; /* its beginning was lost */
    } else if (*owner == OURS) {
        (void)put(&S.keys, code, FOR_RELEASES); /* without room another direction is left out, and that changes nothing */
    }
    return *owner == OURS;
}

/* ---- the dialog of the row, on Canon's task for dialogs ---- */

CODE uint32_t quick_keys_dial(uint32_t event)
{
    if (live_dial(event) == LIVE_DIAL_NONE)
        return 0u;
    return wanted() && put(&S.dials, S.keys.put << KEYS_BEFORE | event, 0u);
}

/* ---- the worker ---- */

CODE void quick_keys_begin(void)
{
    S.keys.got = S.keys.put;
    S.dials.got = S.dials.put;
    S.push = PUSH_OVER;
    S.set_down = S.waited = 0u;
}

CODE uint32_t quick_keys_set_down(void)
{
    return S.set_down;
}

/* A push goes through several directions, and a held one comes again and again: the first one to the left or right counts, once. A slanted one counts
 * as its left or right part, up and down do nothing. In a list of lines (upright) up and down are the steps, and a slanted one counts as its upper or
 * lower part. When it was pressed in, all of it is one SET, at the release. */
CODE static uint32_t stick(uint32_t code, uint32_t upright)
{
    enum { NO = QUICK_KEY_PART, L = QUICK_KEY_LEFT, R = QUICK_KEY_RIGHT };
    static const uint8_t keys[2][STICK_PRESSED - STICK_FIRST] DATA = {{NO, R, L, R, L, R, L, NO}, {L, L, L, R, L, R, R, R}};
    const uint32_t push = S.push;
    if (code == STICK_FREE) {
        S.push = PUSH_OVER;
        return push == PUSH_PRESSED ? QUICK_KEY_SET : QUICK_KEY_PART;
    }
    if (push != PUSH_NEW)
        return QUICK_KEY_PART;
    if (code == STICK_PRESSED) {
        S.push = PUSH_PRESSED;
        return QUICK_KEY_PART;
    }
    const uint32_t key = keys[!!upright][code - STICK_FIRST];
    if (key != QUICK_KEY_PART)
        S.push = PUSH_MOVED;
    return key;
}

/* 1: no key is there now. Or SET or the pressed joystick has just been let go, and the worker has not seen that before: it acts on it one tick later, so a step
 * of a dial that was put into the other list at the same moment is seen too, and done first. SET presses the button to which the dial has gone */
CODE static uint32_t none_or_not_yet(void)
{
    const uint32_t at = S.keys.got;
    if (at == S.keys.put)
        return 1u; /* a release that comes from here on is one that the next tick sees for the first time */
    BARRIER();
    const uint32_t code = S.keys.events[at % QUICK_LIST];
    S.waited = !S.waited && (code == SET_FREE || (code == STICK_FREE && S.push == PUSH_PRESSED));
    return S.waited;
}

/* 1: a step of a dial is the next one, no key came before it that is still in the list */
CODE static uint32_t dial_is_next(void)
{
    const uint32_t at = S.dials.got;
    if (at == S.dials.put)
        return 0u;
    BARRIER();
    return (uint16_t)(S.keys.got - (S.dials.events[at % QUICK_LIST] >> KEYS_BEFORE)) < 0x8000u;
}

CODE uint32_t quick_keys_next(uint32_t upright)
{
    if (dial_is_next())
        return live_dial(take_out(&S.dials) & EVENT_OF_DIAL) == LIVE_DIAL_FORWARD ? QUICK_KEY_RIGHT : QUICK_KEY_LEFT;
    if (none_or_not_yet())
        return QUICK_KEY_NONE;
    const uint32_t event = take_out(&S.keys), code = event & ~BEGINS;
    if (code == SET_PRESSED) {
        S.set_down = 1u;
        return QUICK_KEY_PART;
    }
    if (code == SET_FREE) { /* at the release; not when its press was for the row before */
        const uint32_t down = S.set_down;
        S.set_down = 0u;
        return down ? QUICK_KEY_SET : QUICK_KEY_PART;
    }
    if (event & BEGINS)
        S.push = PUSH_NEW;
    return stick(code, upright);
}

/* ---- the depth-of-field button ---- */
#define LONG 50u         /* ticks: one second */
#define TOO_LONG 500u    /* 10 s without a release: it hangs, or the word is not what we think */
#define BUTTON_WORD 0xE0u /* the word in Canon's record whose highest byte is the button */
#define RAM_FIRST 0x1000u
#define RAM_END 0x40000000u
enum { BUTTON_FREE, BUTTON_DOWN, BUTTON_UNKNOWN };

CODE static uint32_t button_level(void)
{
    const uint32_t record = quick_row_api.read(CANON_DOF_BUTTON);
    if ((record & 3u) || record < RAM_FIRST || record >= RAM_END - BUTTON_WORD - 4u) /* 0 for a while after the start */
        return BUTTON_UNKNOWN;
    const uint32_t level = quick_row_api.read(record + BUTTON_WORD) >> 24;
    return level < BUTTON_UNKNOWN ? level : BUTTON_UNKNOWN;
}

/* A press counts only when the button was seen free before, so one that is held at the start does nothing. It counts at the second, not at the
 * release, and once. */
CODE uint32_t quick_button_long(void)
{
    const uint32_t level = button_level();
    if (level != BUTTON_DOWN || !S.button_free) {
        S.button_free = level == BUTTON_FREE;
        S.button_down = 0u;
        return 0u;
    }
    if (++S.button_down == TOO_LONG)
        S.button_free = 0u;
    return S.button_down == LONG;
}
