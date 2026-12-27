/* SPDX-License-Identifier: GPL-2.0-or-later */
/* No hardware: works with Canon's functions and memory.
 * The button Menu of the quick row (quick_row.h). Nothing of ours opens over a live picture, so it goes the user's way: Canon's key MENU, and when
 * Canon's menu stands, R Mod's first page in it, as SET on its entry opens it. The page is opened on Canon's GUI task, with one of Canon's timers, and that
 * task asks once more whether it is still wanted. When something does not come in time, nothing opens, and Canon's menu is there as always. */
#include "quick_row.h"
#include "video_page.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#define DATA __attribute__((section(".resident_rodata")))
#else
#define CODE
#define DATA
#endif

struct quick_menu_state quick_menu_state;
#define S quick_menu_state

#define KEY_MENU 12u      /* pressed; the next number: let go */
#define KEY_TICKS 5u      /* held for 0.1 s */
#define MENU_STEADY 15u   /* Canon's menu stands without a change for 0.3 s */
#define MOST_TICKS 100u   /* 2 s, then nothing opens any more */

/* Canon's menu is on the screen, its live picture is gone, and there is no recording */
CODE static uint32_t menu_stands(void)
{
    return quick_row_api.read(CANON_GUI_MODE) == CANON_GUI_MODE_IS_MENU && !quick_row_api.read(CANON_LIVE_VIEW_DIALOG) &&
           !quick_row_api.read(CANON_RECORDING_STATE);
}

/* ---- on Canon's GUI task ---- */
CODE static void open_page(uint32_t time, uint32_t request)
{
    (void)time;
    if (!live_request_claim(&S.request, request))
        return;
    if (S.wanted && menu_stands() && !video_page_open()) /* open already: the user was faster */
        video_page_from_row();
    live_request_answer(&S.request, LIVE_FINE, request);
}
CODE static void cancelled(uint32_t time, uint32_t request)
{
    (void)time;
    live_dialog_cancelled(&S.request, request);
}

/* ---- on the worker ---- */
CODE void quick_menu_press(void)
{
    if (S.ticks || S.request.posted != S.request.served) /* the last one is still at work */
        return;
    S.ticks = 1u;
    S.steady = S.asked = 0u;
    S.wanted = 1u;
    quick_row_api.post(0u, KEY_MENU, 0u, 1u);
}

/* 1: the page was asked for, and Canon's GUI task has answered */
CODE static uint32_t done(void)
{
    static const struct live_dialog_owner opener DATA = {.apply = open_page, .cancelled = cancelled};
    const uint32_t may_ask = live_request_free(&S.request);
    if (S.asked)
        return S.request.posted == S.request.served;
    S.steady = menu_stands() ? S.steady + 1u : 0u;
    if (S.steady >= MENU_STEADY && may_ask && live_request_timers(&S.request)) {
        const uint32_t before = S.request.posted;
        live_request_post(&S.request, &opener);
        S.asked = S.request.posted != before;
    }
    return 0u;
}

CODE void quick_menu_step(void)
{
    if (!S.ticks) {
        (void)live_request_free(&S.request); /* an answer that comes late */
        return;
    }
    if (++S.ticks == 1u + KEY_TICKS)
        quick_row_api.post(0u, KEY_MENU + 1u, 0u, 1u);
    if (done() || S.ticks > MOST_TICKS)
        S.wanted = S.ticks = 0u;
}
