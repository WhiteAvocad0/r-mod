/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * Takes Canon's histogram away while a diagram of R Mod's is there (canon_histogram.h). The worker compares and asks; Canon's GUI task, which alone makes and
 * deletes the dialog, looks again and calls Canon. So the dialog that it sees is there for the whole call. */
#include "canon_histogram.h"
#include "scopes.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct canon_histogram_state canon_histogram_state;
#define S canon_histogram_state
#ifdef OBSERVER_FIRMWARE
const struct canon_histogram_api canon_histogram_api DATA = {(void (*)(uint32_t))CANON_HISTOGRAM_SHOW};
#endif

CODE static uint32_t word(uint32_t address)
{
    return live_dialog_api.read(address);
}

/* An address that Canon has made: its dialogs do not lie in the same memory as its other objects, so only what cannot be one is refused */
CODE static uint32_t pointer_ok(uint32_t address)
{
    return !(address & 3u) && address >= 0x1000u && address < 0x80000000u;
}

enum { NO_DIALOG, HIDDEN, SHOWN };
/* Canon's dialog: its mark, then its window; the second word of the window is 1 while it is on the screen */
CODE static uint32_t dialog_state(void)
{
    const uint32_t dialog = word(CANON_HISTOGRAM_DIALOG);
    if (!pointer_ok(dialog) || word(dialog) != word(CANON_DIALOG_TAG))
        return NO_DIALOG;
    const uint32_t window = word(dialog + 4u);
    if (!pointer_ok(window))
        return NO_DIALOG;
    return word(window + 4u) ? SHOWN : HIDDEN;
}

CODE static uint32_t live_view_shown(void)
{
    return word(CANON_LIVE_DIALOGS_SHOWN) == 1u;
}

/* Canon has hidden all of its live view, for a menu, and shows the histogram itself when it comes back. Until then it is still ours to give back */
CODE static uint32_t hidden_by_canon(uint32_t state)
{
    return state == HIDDEN && !live_view_shown();
}

CODE static uint32_t must_go(void)
{
    return video_setting_is(VIDEO_SET_CANON_HISTOGRAM, VIDEO_HISTOGRAM_HIDE) &&
           (S.coming || __atomic_load_n(&scopes_state.shown, __ATOMIC_RELAXED));
}

/* ---- on Canon's GUI task ---- */
CODE static void change(uint32_t time, uint32_t request)
{
    (void)time;
    if (!live_request_claim(&S.request, request))
        return;
    const uint32_t state = dialog_state(), dialog = word(CANON_HISTOGRAM_DIALOG);
    if (S.request.dialog != dialog) /* Canon has made another one since. If that one is hidden, it is not because of us */
        S.request.dialog = 0u;
    if (must_go()) {
        if (state == SHOWN) {
            canon_histogram_api.show(0u);
            S.request.dialog = dialog;
            S.request.made = S.request.made + 1u;
        }
    } else if (S.request.dialog && !hidden_by_canon(state)) {
        if (state == HIDDEN)
            canon_histogram_api.show(1u);
        S.request.dialog = 0u;
    }
    live_request_answer(&S.request, LIVE_FINE, request);
}
CODE static void cancelled(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_cancelled(&S.request, request);
}

/* ---- on the worker ---- */

/* That a diagram comes is a guess, and it can be wrong for ever. So the ticks spent with waiting are given back only when a diagram is really there: the
 * user is never longer than 3 s without both, however often it is tried. Under a menu and in playback nothing of the live view is on the screen, and
 * that time does not count. */
CODE static void expect(void)
{
    const uint32_t expected = scopes_state.expected;
    if (scopes_state.shown)
        S.waited = 0u;
    else if ((expected || S.request.dialog) && S.waited < CANON_HISTOGRAM_WAIT && dialog_state() != NO_DIALOG && live_view_shown() &&
             ++S.waited == CANON_HISTOGRAM_WAIT)
        S.gone = CANON_HISTOGRAM_BACK; /* waited long enough: back at once */
    S.coming = expected && S.waited < CANON_HISTOGRAM_WAIT;
}

/* 1: Canon's histogram is not as it should be */
CODE static uint32_t wrong(uint32_t hide)
{
    const uint32_t state = dialog_state();
    if (hide)
        return state == SHOWN;
    return S.request.dialog && S.gone >= CANON_HISTOGRAM_BACK && !hidden_by_canon(state);
}

CODE void canon_histogram_step(void)
{
    static const struct live_dialog_owner calls DATA = {.apply = change, .cancelled = cancelled};
    struct live_dialog *const request = &S.request;
    if (!scopes_api.active())
        return; /* the boot checks refused the mod */
    expect();
    const uint32_t hide = must_go();
    if (hide)
        S.gone = 0u;
    else if (S.gone < CANON_HISTOGRAM_BACK)
        ++S.gone;
    if (request->pause)
        --request->pause;
    if (!live_request_free(request))
        return;
    if (!wrong(hide)) {
        request->refused = LIVE_FINE;
    } else if ((!request->pause || (!hide && !request->refused)) && live_request_timers(request)) { /* giving back does not wait after a good answer */
        request->asked_on = hide;
        live_request_post(request, &calls);
    }
    if (request->posted || request->refused)
        live_request_log(request, CANON_HISTOGRAM_ROW);
}
