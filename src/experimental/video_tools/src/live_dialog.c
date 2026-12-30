/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * When a dialog of R Mod is made and removed (live_dialog.h).
 *
 * One request at a time: the worker writes down what it wants and gives the request a number; Canon's timer calls live_dialog_apply() on
 * Canon's GUI task, which deletes the old dialog, makes the new one and answers with the number. A refusal is never the end: the worker
 * asks again after a pause, for as long as the camera runs. */
#include "live_dialog.h"
#ifdef OBSERVER_FIRMWARE
#include "observer.h"
#include "observer-source.h"
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

/* Canon has 30 timers for everybody and stops the camera when somebody asks for one more. So they are counted before each request, and
 * the last 8 stay for Canon. The count is no reservation, therefore so many. */
#define TIMERS 30u
#define TIMERS_FOR_CANON 8u /* these stay free, also while we have ours */
#define TIMER_MS 10u
/* Ticks */
#define SHORT_PAUSE 5u  /* between two dialogs */
#define FEW_PAUSE 25u   /* too few timers are free */
#define LONG_PAUSE 250u /* after a refusal, 5 s */
#define LOST_AFTER 250u /* a timer that is never called */
/* Canon's events for a dialog */
#define EVENT_END 0x804u    /* the live view ends, and Canon deletes the dialog after our answer */
#define EVENT_DELETE 0x805u /* a dialog is to go: "argument" says which */
#define PASS_ON 1u
/* CANON_LIVE_VIEW_OVER */
#define OVER_QUICK_CONTROL 3u
#define OVER_MESSAGE 61u
/* The place in a dialog of Canon's, in bytes: its event function, as it was given to Canon. The first word is a mark that every dialog has for as
 * long as it exists */
#define DIALOG_EVENT 0x54u

#ifdef R5_VIDEO_MENU
#define SHARED /* canon_histogram.c sends requests of its own in the same way */
#else
#define SHARED static
#endif

/* The other task sees what was written before this point first */
#define BARRIER() __atomic_thread_fence(__ATOMIC_SEQ_CST)

#ifdef OBSERVER_FIRMWARE
CODE static uint32_t native_read(uint32_t address)
{
    return *(const volatile uint32_t *)(uintptr_t)address;
}
CODE static void native_write(uint32_t address, uint32_t value)
{
    *(volatile uint32_t *)(uintptr_t)address = value;
}
static const char row[] DATA = "R5LD O=%u A=%u D=%u W=%u N=%u";
CODE static void native_log(uint32_t number, uint32_t asked, uint32_t dialog, uint32_t why, uint32_t made)
{
    observer_api.debug(OBSERVER_CLASS, OBSERVER_LEVEL, row, number, asked, dialog, why, made);
}
const struct live_dialog_api live_dialog_api DATA = {
    native_read,
    native_write,
    native_log,
    (uint32_t(*)(uint32_t, uint32_t *))CANON_QUEUE_COUNT,
    (uint32_t(*)(uint32_t, live_dialog_call, live_dialog_call, uint32_t))CANON_GUI_TIMER,
    (uint32_t(*)(uint32_t, uint32_t, live_dialog_handler, uint32_t, uint32_t))CANON_DIALOG_CREATE,
    (void (*)(uint32_t, uint32_t))CANON_DIALOG_PASS_KEYS,
    (void (*)(uint32_t, uint32_t))CANON_DIALOG_PLACE,
    (void (*)(uint32_t))CANON_DIALOG_SHOW,
    (void (*)(uint32_t))CANON_DIALOG_DRAW,
    (void (*)(uint32_t))CANON_DIALOG_DELETE,
};
#endif

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

CODE static uint32_t same_view(const uint32_t *a, const uint32_t *b)
{
    uint32_t other = 0u;
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i)
        other |= a[i] ^ b[i];
    return !other;
}

CODE static void copy_view(uint32_t *to, const uint32_t *from)
{
    for (uint32_t i = 0u; i < LIVE_VIEW_WORDS; ++i)
        ((volatile uint32_t *)to)[i] = from[i]; /* volatile: the image has no memcpy */
}

CODE uint32_t live_dialog_picture(uint32_t display)
{
    const uint32_t over = word(CANON_LIVE_VIEW_OVER);
    return !word(CANON_GUI_MODE) && word(CANON_LIVE_VIEW_DIALOG) && over != OVER_QUICK_CONTROL && over != OVER_MESSAGE &&
           word(CANON_GUI_DISPLAY) == display;
}

/* 1: at this address is still the dialog that we made. Canon can have deleted it without telling and made one of its own at the same
 * address. The mark alone would then be right, and we would delete Canon's dialog. Number and event function alone can be left over from
 * the deleted one, because Canon clears only the mark. So all three count. On the worker the answer is only a hint. */
CODE static uint32_t still_ours(const struct live_dialog_owner *owner, uint32_t dialog)
{
    return word(dialog) == word(CANON_DIALOG_TAG) && word(dialog + LIVE_DIALOG_NUMBER) == live_table_number(owner->number) &&
           word(dialog + DIALOG_EVENT) == (uint32_t)(uintptr_t)owner->event;
}

/* ---- on Canon's GUI task ---- */

/* The worker gives up a request that is not called for five seconds. "begun" and "posted" are written and read crosswise with a barrier
 * between, so at least one of the two tasks sees the other. Returns 0 when the request has been given up: then nothing may be touched. */
CODE SHARED uint32_t live_request_claim(struct live_dialog *d, uint32_t request)
{
    d->begun = request;
    BARRIER();
    if (request == d->posted)
        return 1u;
    d->begun = 0u;
    return 0u;
}

CODE SHARED void live_request_answer(struct live_dialog *d, uint32_t why, uint32_t request)
{
    d->why = why;
    BARRIER(); /* the answer before its number */
    d->served = request;
}

/* Canon stops the camera when it is to delete something that is no dialog any more. So an address where ours is no longer is only
 * forgotten. Look and call are in one go on Canon's task, where it makes and deletes its dialogs too, so nothing comes between. */
CODE static void take_away(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    const uint32_t dialog = d->dialog;
    d->dialog = 0u;
    if (dialog && still_ours(owner, dialog))
        live_dialog_api.destroy(dialog);
}

/* Makes the dialog that was asked for. The view is asked once more, because the live picture or the display can have changed since. */
CODE static uint32_t make(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t now[LIVE_VIEW_WORDS];
    if (!owner->wanted(now) || !same_view(now, d->asked))
        return LIVE_NOT_WANTED;
    if (!owner->write(d->asked)) /* the old dialog is gone, so nobody reads it */
        return LIVE_NO_FORM;
    live_table_put(owner->number, owner->resource);
    if (!live_table_in_use()) /* right before the call: with an unknown number Canon makes an empty dialog and says nothing */
        return LIVE_NO_TABLE;
    const uint32_t dialog = live_dialog_api.create(0u, 0u, owner->event, live_table_number(owner->number), 0u);
    if (!dialog || (dialog & 1u))
        return LIVE_REFUSED;
    if (!still_ours(owner, dialog)) {
        /* It was made just now, so it is ours for sure. If it does not say so, we could never tell it from one of Canon's later, and each new one
         * would stay for ever. So it goes now, before anybody has seen it. */
        live_dialog_api.destroy(dialog);
        return LIVE_UNKNOWN;
    }
    live_dialog_api.pass_keys(dialog, 0u); /* without it the dialog would swallow the cross keys */
    live_dialog_api.place(dialog, d->asked[0]);
    copy_view(d->drawn, d->asked);
    d->dialog = dialog;
    d->made = d->made + 1u;
    live_dialog_api.show(dialog);
    live_dialog_api.draw(dialog);
    return LIVE_FINE;
}

CODE void live_dialog_apply(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t request)
{
    if (!live_request_claim(d, request))
        return;
    take_away(d, owner);
    live_request_answer(d, d->asked_on ? make(d, owner) : LIVE_FINE, request);
}

CODE void live_dialog_cancelled(struct live_dialog *d, uint32_t request)
{
    if (live_request_claim(d, request))
        live_request_answer(d, LIVE_NOT_WANTED, request);
}

CODE uint32_t live_dialog_event(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t dialog, uint32_t event, uint32_t argument)
{
    if (!dialog || dialog != d->dialog) /* an event for one that is no longer ours */
        return PASS_ON;
    if (event == EVENT_END)
        d->dialog = 0u;
    if (event != EVENT_DELETE)
        return PASS_ON;
    take_away(d, owner);
    return argument == dialog ? 0u : PASS_ON;
}

/* ---- on the worker ---- */

CODE static void wait_after(struct live_dialog *d, uint32_t why, uint32_t ticks)
{
    d->refused = why;
    d->pause = ticks;
}

/* Gives up a request that Canon has not called for five seconds. The number goes on, so a call that comes later does nothing. A call that
 * has begun is never given up. */
CODE static void give_up(struct live_dialog *d)
{
    const uint32_t request = d->posted;
    d->posted = request + 1u;
    BARRIER(); /* see live_request_claim() */
    if (d->begun == request) {
        d->posted = request;
        return;
    }
    d->served = d->seen = request + 1u;
    d->waited = 0u;
    wait_after(d, LIVE_LOST, LONG_PAUSE);
}

/* 1: no request is open, and a new one may be made. Canon frees a timer only after its call, so one tick later than the answer. */
CODE SHARED uint32_t live_request_free(struct live_dialog *d)
{
    const uint32_t served = d->served;
    BARRIER();
    if (d->posted != served) {
        if (++d->waited >= LOST_AFTER)
            give_up(d);
        return 0u;
    }
    if (d->seen == served)
        return 1u;
    d->seen = served;
    d->waited = 0u;
    d->refused = LIVE_FINE;
    d->pause = d->why > LIVE_NOT_WANTED ? LONG_PAUSE : SHORT_PAUSE;
    return 0u;
}

CODE SHARED uint32_t live_request_timers(struct live_dialog *d)
{
    const uint32_t queue = word(CANON_GUI_TIMERS); /* Canon keeps the free ones as messages in a queue */
    uint32_t spare = 0u;
    if (!queue || (queue & 1u) || live_dialog_api.count(queue, &spare) || spare > TIMERS) {
        wait_after(d, LIVE_NO_TIMER, LONG_PAUSE);
        return 0u;
    }
    if (spare <= TIMERS_FOR_CANON) {
        wait_after(d, LIVE_FEW_TIMERS, FEW_PAUSE);
        return 0u;
    }
    return 1u;
}

CODE SHARED void live_request_post(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    const uint32_t request = d->posted + 1u;
    d->posted = request;
    BARRIER();
    const uint32_t timer = live_dialog_api.timer(TIMER_MS, owner->apply, owner->cancelled, request);
    if (timer && !(timer & 1u))
        return;
    d->posted = request - 1u;
    wait_after(d, LIVE_NO_TIMER, LONG_PAUSE);
}

/* 1: the screen shows what is wanted */
CODE static uint32_t right_already(struct live_dialog *d, const struct live_dialog_owner *owner, uint32_t on, const uint32_t *view)
{
    const uint32_t dialog = d->dialog;
    if (!on)
        return !dialog;
    if (!dialog)
        return 0u;
    if (still_ours(owner, dialog))
        return same_view(view, d->drawn);
    if (d->refused != LIVE_GONE) /* a new one after the pause, not at once: it does not come and go ten times a second, whatever the reason */
        wait_after(d, LIVE_GONE, LONG_PAUSE);
    return 0u;
}

CODE static void ask(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    uint32_t view[LIVE_VIEW_WORDS];
    const uint32_t lost = d->dialog && !live_table_in_use(); /* and another one than Canon's is there: see live_dialog_step() */
    const uint32_t on = !lost && owner->wanted(view);
    if (right_already(d, owner, on, view)) {
        d->refused = LIVE_FINE;
        return;
    }
    if (d->pause && !lost && (on || d->refused)) { /* what has to go goes without the short pause */
        --d->pause;
        return;
    }
    if (on && !live_table_ready()) {
        wait_after(d, LIVE_NO_TABLE, LONG_PAUSE);
        return;
    }
    if (!live_request_timers(d))
        return;
    if (on)
        copy_view(d->asked, view);
    d->asked_on = on;
    live_request_post(d, owner);
}

/* One row in Canon's log when something has changed */
CODE SHARED void live_request_log(struct live_dialog *d, uint32_t number)
{
    const uint32_t why = d->refused ? d->refused : d->why, there = d->dialog != 0u;
    const uint32_t state = 0x80000000u | why << 8 | there << 1 | d->asked_on;
    if (state == d->logged)
        return;
    d->logged = state;
    live_dialog_api.log(number, d->asked_on, there, why, d->made);
}

CODE void live_dialog_step(struct live_dialog *d, const struct live_dialog_owner *owner)
{
    /* While a dialog of ours is open, Canon has to find its number: a change of the language would stop the camera (live_table.c). So the
     * table goes in again at once, whatever else is open. If somebody has put a third table there, the dialog goes as soon as Canon's
     * task takes the request; calling the window system from here is not allowed. */
    if (d->dialog)
        (void)live_table_ready();
    if (live_request_free(d))
        ask(d, owner);
    if (d->posted || d->refused) /* never wanted: no row */
        live_request_log(d, owner->number);
}
