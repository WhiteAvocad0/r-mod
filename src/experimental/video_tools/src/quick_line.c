/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Only calculation: no hardware, nothing of Canon's is read or called.
 * The buttons of the quick row that move the line of Select Line, and how one that is held goes on by itself (quick_row.h). Worker task. */
#include "quick_row.h"
#include "video_line.h"
#include "video_number_page.h"
#include "video_settings.h"
#ifdef OBSERVER_FIRMWARE
#define CODE __attribute__((section(".resident_text")))
#else
#define CODE
#endif

struct quick_line_state quick_line_state;
#define S quick_line_state
#define HOLD 25u  /* ticks: half a second, then it goes on */
#define AGAIN 5u  /* and from there on ten steps in a second at the most */
#define TEN 10u

CODE uint32_t quick_line_number(void)
{
    return video_line_number(video_line(), video_movie_lines());
}

/* The lines count from the top, so up is a smaller number. From 2160 lines on there are only even ones, and one step is two lines. */
CODE void quick_line_press(uint32_t button)
{
    const uint32_t lines = video_movie_lines(); /* asked once: with two sizes in one step the line would jump to an end of the picture */
    const uint32_t last = video_line_number(VIDEO_LINE_PARTS - 1u, lines), now = video_line_number(video_line(), lines);
    const uint32_t step = button == QUICK_UP_10 || button == QUICK_DOWN_10 ? TEN : last & 1u ? 1u : 2u;
    uint32_t to = now;
    if (button == QUICK_MIDDLE) {
        quick_row_put_line(VIDEO_LINE_MIDDLE);
        return;
    }
    if (button == QUICK_UP_10 || button == QUICK_UP_1)
        to = now > step ? now - step : 0u;
    else if (button == QUICK_DOWN_1 || button == QUICK_DOWN_10)
        to = last - now > step ? now + step : last;
    if (to != now)
        quick_row_put_line(video_line_part(to, lines));
}

CODE uint32_t quick_line_hold(uint32_t place, uint32_t by)
{
    if (!place || place != S.place || by != S.by) {
        if (place)
            S.again = 0u;
        S.place = place;
        S.by = by;
        S.ticks = 0u;
        return 0u;
    }
    S.ticks += S.ticks < HOLD;
    return S.ticks == HOLD;
}

CODE void quick_line_again(uint32_t button)
{
    quick_line_press(button);
    S.ticks = HOLD - AGAIN;
    S.again = S.by;
}

CODE uint32_t quick_line_was_held(uint32_t by)
{
    if (S.again != by)
        return 0u;
    S.again = S.ticks = 0u;
    return 1u;
}
